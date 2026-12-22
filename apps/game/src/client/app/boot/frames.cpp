// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/boot/frames.h"
#include "library/platform/trace/trace.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/settings/settings.h"
#include <algorithm>
#include <cmath>
#include <json/json.h>
#include <set>
#include <sstream>
#include <stdexcept>

namespace boot {

namespace {
Json::Value column(const std::vector<double> &v, size_t length);
Frames::Leg legOf(const Json::Value &j, const std::string &file);
} // namespace

std::unique_ptr<Frames> Frames::boot(const Files &files)
{
	std::string text;
	if (!fs::ReadFile(files.legs, text))
		throw std::runtime_error("perf_frames: its legs can't be read from " + files.legs);
	Json::Value list;
	std::istringstream in(text);
	std::string why;
	if (!Json::parseFromStream(Json::CharReaderBuilder(), in, &list, &why) || !list.isArray() || list.empty())
		throw std::runtime_error("perf_frames: " + files.legs + " isn't a list of legs: " + why);
	Opts o{ .out = files.out, .legs = {}, .limit = files.limit, .near_only = files.near_only };
	for (const Json::Value &j : list)
		o.legs.push_back(legOf(j, files.legs));
	return std::make_unique<Frames>(std::move(o));
}

Frames::Frames(Opts o) :
	o(o), m_watch(Watch::Opts{ .out = o.out + ".boot", .limit = o.limit, .near_only = o.near_only })
{
}

std::optional<Frames::Pose> Frames::step(const v3f &standing, float dtime)
{
	if (m_done)
		return std::nullopt;
	if (!m_settled) {
		// (the watch ends when near and far are still for a while, or at its limit: measured then regardless)
		if (!m_watch.step())
			return std::nullopt;
		m_settled = true;
		m_origin = standing / BS;
		const std::vector<trace::Frame> seen = trace::framesSince(0);
		m_frame = seen.empty() ? 0 : seen.back().id;
	} else {
		// the frames that ended since the last step were drawn as it left things: theirs is the phase it chose
		record(m_into);
		if (!m_land)
			m_time += dtime;
	}
	// on to the next leg once this one's held and its census shown
	while (m_leg < o.legs.size()) {
		const Leg &leg = o.legs[m_leg];
		if (m_land || m_time < leg.hold || m_census < leg.census)
			break;
		m_leg++;
		m_time = 0;
		m_census = 0;
		m_warming = false;
	}
	if (m_leg >= o.legs.size()) {
		g_settings->setBool("ground_march_census", false);
		m_done = true;
		write();
		return std::nullopt;
	}
	const Leg &leg = o.legs[m_leg];
	// a leg's warm-up: watched from its first frame at its place until the land there is still (or `warm` runs out)
	if (!m_warming && leg.warm > 0) {
		m_warming = true;
		m_land = std::make_unique<Watch>(Watch::Opts{ .out = "", .limit = float(double(trace::now()) / 1e9 + leg.warm), .since = m_frame,
				.near_only = leg.near_only });
	}
	if (m_land && m_land->step()) {
		phase(leg.name).settled = m_land->settled();
		if (!m_land->settled())
			warningstream << "perf_frames: leg " << leg.name << "'s land didn't settle in " << leg.warm << " s: measured regardless; still busy: " << m_land->busy() << std::endl;
		m_land.reset();
	}
	const bool census = !m_land && m_time >= leg.hold;
	g_settings->setBool("ground_march_census", census);
	if (census)
		m_census++;
	m_into = m_land ? nullptr : &phase(census ? leg.name + ".census" : leg.name);
	const float moved = std::min<double>(m_time, leg.hold);
	const v3f at = (leg.relative ? *m_origin : v3f()) + leg.at + leg.velocity * moved;
	return Pose{ at * BS, leg.yaw, leg.pitch };
}

// A phase by name, made the first time it's asked for (the report keeps the order they're made in)
Frames::Phase &Frames::phase(const std::string &name)
{
	for (auto &[n, p] : m_phases)
		if (n == name)
			return p;
	return m_phases.emplace_back(name, Phase{}).second;
}

// The frames ended since the last call: into the phase, or passed over
void Frames::record(Phase *phase)
{
	for (const trace::Frame &frame : trace::framesSince(m_frame)) {
		m_frame = frame.id;
		if (!phase)
			continue;
		const size_t n = phase->frame_ms.size();
		phase->frame_ms.push_back((frame.end - frame.start) / 1e6);
		for (const trace::Frame::Thread &t : frame.threads) {
			if (t.thread != "Main")
				continue;
			for (const auto &[zone, ns] : t.parts) {
				std::vector<double> &col = phase->zones[trace::nameOf(zone)];
				col.resize(n + 1, 0.0);
				col[n] += ns / 1e6;
			}
		}
		for (const auto &[name, value] : frame.counters) {
			std::vector<double> &col = phase->counters[trace::nameOf(name)];
			col.resize(n + 1, 0.0);
			col[n] = value;
		}
	}
}

void Frames::write() const
{
	Json::Value report;
	for (const auto &[name, phase] : m_phases) {
		Json::Value &p = report["phases"][name];
		const size_t n = phase.frame_ms.size();
		p["frame_ms"] = column(phase.frame_ms, n);
		p["settled"] = phase.settled;
		p["zones"] = Json::objectValue;
		for (const auto &[zone, col] : phase.zones)
			p["zones"][zone] = column(col, n);
		p["counters"] = Json::objectValue;
		for (const auto &[counter, col] : phase.counters)
			p["counters"][counter] = column(col, n);
	}
	std::ostringstream text;
	text << report;
	if (!fs::safeWriteToFile(o.out, text.str()))
		throw std::runtime_error("perf_frames: the report can't be written to " + o.out);
	actionstream << "perf_frames: report in " << o.out << std::endl;
}

namespace {
Frames::Leg legOf(const Json::Value &j, const std::string &file)
{
	static const std::set<std::string> KNOWN = { "name", "at", "relative", "yaw", "pitch", "velocity", "warm", "hold", "census", "near_only" };
	if (!j.isObject() || !j["name"].isString())
		throw std::runtime_error("perf_frames: a leg in " + file + " has no name");
	for (const std::string &key : j.getMemberNames())
		if (!KNOWN.count(key))
			throw std::runtime_error("perf_frames: leg " + j["name"].asString() + " in " + file + ": unknown field " + key);
	const auto vec = [&](const char *key) {
		const Json::Value &v = j[key];
		if (v.isNull())
			return v3f();
		if (!v.isArray() || v.size() != 3)
			throw std::runtime_error("perf_frames: leg " + j["name"].asString() + ": " + key + " isn't [x, y, z]");
		return v3f(v[0].asFloat(), v[1].asFloat(), v[2].asFloat());
	};
	Frames::Leg leg;
	leg.name = j["name"].asString();
	leg.at = vec("at");
	leg.relative = j.get("relative", true).asBool();
	leg.yaw = j.get("yaw", 0).asFloat();
	leg.pitch = j.get("pitch", 0).asFloat();
	leg.velocity = vec("velocity");
	leg.warm = j.get("warm", 0).asFloat();
	leg.hold = j.get("hold", 10).asFloat();
	leg.census = j.get("census", 0).asUInt();
	leg.near_only = j.get("near_only", false).asBool();
	return leg;
}

// A column padded to the phase's frame count (what a frame didn't report is 0)
Json::Value column(const std::vector<double> &v, size_t length)
{
	Json::Value a = Json::arrayValue;
	for (size_t i = 0; i < length; i++)
		a.append(i < v.size() ? std::round(v[i] * 1000) / 1000 : 0.0);
	return a;
}
} // namespace

} // namespace boot
