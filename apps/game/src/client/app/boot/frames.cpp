// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/boot/frames.h"
#include "library/platform/trace/trace.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/system/log.h"
#include <cmath>
#include <json/json.h>
#include <sstream>
#include <stdexcept>

namespace boot {

namespace {
const float PITCH = 0; // degrees: the horizon level
const float YAW = 0;   // degrees: along +Z, the same way each run
Json::Value column(const std::vector<double> &v, size_t length);
} // namespace

Frames::Frames(Opts o) :
	o(o), m_watch(Watch::Opts{ o.out + ".boot", o.limit })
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
	}
	m_time += dtime;
	const bool still = m_time < o.still;
	record(still ? m_still : m_moving);
	if (m_time >= o.still + o.move) {
		m_done = true;
		write();
		return std::nullopt;
	}
	const v3f start = *m_origin + v3f(0, o.over, 0);
	if (still)
		return Pose{ start * BS, YAW, PITCH };
	// along its yaw: +Z at yaw 0
	return Pose{ (start + v3f(0, 0, (m_time - o.still) * o.speed)) * BS, YAW, PITCH };
}

// The frames ended since the last call, into the phase
void Frames::record(Phase &phase)
{
	for (const trace::Frame &frame : trace::framesSince(m_frame)) {
		m_frame = frame.id;
		const size_t n = phase.frame_ms.size();
		phase.frame_ms.push_back((frame.end - frame.start) / 1e6);
		for (const trace::Frame::Thread &t : frame.threads) {
			if (t.thread != "Main")
				continue;
			for (const auto &[zone, ns] : t.parts) {
				std::vector<double> &col = phase.zones[trace::nameOf(zone)];
				col.resize(n + 1, 0.0);
				col[n] += ns / 1e6;
			}
		}
		for (const auto &[name, value] : frame.counters) {
			std::vector<double> &col = phase.counters[trace::nameOf(name)];
			col.resize(n + 1, 0.0);
			col[n] = value;
		}
	}
}

void Frames::write() const
{
	Json::Value report;
	const std::pair<const char *, const Phase *> phases[] = { { "still", &m_still }, { "moving", &m_moving } };
	for (const auto &[name, phase] : phases) {
		Json::Value &p = report["phases"][name];
		const size_t n = phase->frame_ms.size();
		p["frame_ms"] = column(phase->frame_ms, n);
		p["zones"] = Json::objectValue;
		for (const auto &[zone, col] : phase->zones)
			p["zones"][zone] = column(col, n);
		p["counters"] = Json::objectValue;
		for (const auto &[counter, col] : phase->counters)
			p["counters"][counter] = column(col, n);
	}
	std::ostringstream text;
	text << report;
	if (!fs::safeWriteToFile(o.out, text.str()))
		throw std::runtime_error("perf_frames: the report can't be written to " + o.out);
	actionstream << "perf_frames: report in " << o.out << std::endl;
}

namespace {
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
