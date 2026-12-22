// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/boot/watch.h"
#include "library/platform/trace/trace.h"
#include "src/engine/platform/network/networkprotocol.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/system/log.h"
#include <algorithm>
#include <cctype>
#include <json/json.h>
#include <sstream>
#include <stdexcept>

namespace boot {

namespace {
double ms(u64 ns);
std::string pool(const std::string &thread);
bool watched(const std::string &counter);
// The trace counters it reads, by their interned ids.
struct Ids
{
	u32 decode, mesh, upload, drawn, far_chosen, far_pending, far_holes, far_unready, far_standins, far_sight;
};
const Ids &ids();
} // namespace

Watch::Watch(Opts o) :
	o(std::move(o)), m_frame(this->o.since)
{
}

bool Watch::step()
{
	if (m_done)
		return true;
	const Ids &id = ids();
	for (const trace::Frame &frame : trace::framesSince(m_frame)) {
		m_frame = frame.id;
		u64 arrived = 0;
		for (const trace::net::Total &t : frame.net)
			if (t.dir == trace::net::Dir::In && (t.command == TOCLIENT_BLOCKDATA || t.command == TOCLIENT_NATURAL))
				arrived += t.count;
		m_now.blocks += arrived;
		m_frames++;
		for (const trace::Frame::Thread &t : frame.threads)
			for (const auto &[zone, ns] : t.parts)
				m_spent[pool(t.thread) + ": " + trace::nameOf(zone)] += ms(ns);
		for (const auto &[name, value] : frame.counters) {
			if (name == id.decode) m_now.decode = value;
			else if (name == id.mesh) m_now.mesh = value;
			else if (name == id.upload) m_now.upload = value;
			else if (name == id.drawn) m_now.drawn = value;
			else if (name == id.far_chosen) m_now.far_chosen = value;
			else if (name == id.far_pending) m_now.far_pending = value;
			else if (name == id.far_holes) m_now.far_holes = value;
			else if (name == id.far_unready) m_now.far_unready = value;
			else if (name == id.far_standins) m_now.far_standins = value;
			else if (name == id.far_sight) m_now.far_sight = value;
			else if (const std::string &n = trace::nameOf(name); watched(n))
				m_counters[n] += value;
		}
		const double at = ms(frame.end);
		if (arrived > 0)
			m_near.busy = at; // (a block arriving is work, even one that needs no mesh)
		read(at, m_now);
	}
	const double now = ms(trace::now());
	const bool over = now > o.limit * 1000;
	if ((m_near.settled && (m_far.settled || o.near_only)) || over) {
		m_settled = !over;
		if (!o.out.empty())
			write(!over);
		m_done = true;
	}
	return m_done;
}

std::string Watch::busy() const
{
	std::ostringstream said;
	if (!m_near.settled)
		said << "near (blocks " << m_now.blocks << ", decoding " << m_now.decode << ", meshing " << m_now.mesh
		     << ", uploading " << m_now.upload << ") ";
	if (!m_far.settled)
		said << "far (tiles " << m_now.far_chosen << ", pending " << m_now.far_pending << ", holes " << m_now.far_holes
		     << ", unready " << m_now.far_unready << ", stand-ins " << m_now.far_standins << ")";
	return said.str();
}

void Watch::read(double at, const Now &now)
{
	if (!m_near.first && now.drawn > 0)
		m_near.first = at;
	if (!m_far.first && now.far_sight > 0)
		m_far.first = at;
	// (what waits to be decoded or meshed is work only while it moves: blocks at the edge wait on
	// neighbours that never come, and a block stuck undecoded is reported as left, not waited for)
	if (now.blocks == 0 || now.upload > 0 || now.mesh != m_was.mesh || now.decode != m_was.decode)
		m_near.busy = at;
	m_was = now;
	if (now.far_chosen == 0 || now.far_pending > 0 || now.far_holes > 0 || now.far_unready > 0 || now.far_standins > 0)
		m_far.busy = at;
	// settled once still for HOLD; work after that (a late block) unsettles it, and it's measured again
	m_near.settled = at - m_near.busy >= HOLD_MS;
	m_far.settled = at - m_far.busy >= HOLD_MS;
	if (at - m_sampled >= SAMPLE_MS) {
		m_sampled = at;
		m_series.push_back({ at, (double)now.blocks, now.decode, now.mesh, now.upload, now.drawn, now.far_chosen,
				now.far_pending, now.far_holes, now.far_unready, now.far_standins, (double)m_frames });
		for (auto &[what, sum] : m_counters)
			sum /= std::max(1u, m_frames);
		m_load.push_back({ at, std::move(m_spent), std::move(m_counters) });
		m_spent.clear();
		m_counters.clear();
		m_frames = 0;
	}
}

void Watch::write(bool settled) const
{
	Json::Value report;
	report["settled"] = settled;
	Json::Value &marks = report["marks"] = Json::arrayValue;
	for (const trace::Mark &m : trace::marksSince(0)) {
		if (m.lane != "startup")
			continue;
		Json::Value mark;
		mark["what"] = m.what;
		mark["start"] = ms(m.start);
		mark["end"] = ms(m.end);
		marks.append(mark);
	}
	Json::Value &join = report["join"] = Json::arrayValue;
	for (const trace::net::Event &e : trace::net::eventsSince(0)) {
		if (e.what.empty())
			continue; // (a message's first arrival: the debugger's Join waterfall has those)
		Json::Value event;
		event["what"] = e.what;
		event["at"] = ms(e.time);
		join.append(event);
	}
	auto side = [&](const Side &s) {
		Json::Value v;
		v["first"] = s.first ? Json::Value(*s.first) : Json::Value();
		v["settled"] = s.settled ? Json::Value(s.busy) : Json::Value(); // the last moment it had work
		return v;
	};
	report["near"] = side(m_near);
	report["near"]["blocks"] = (Json::UInt64)m_now.blocks;
	report["near"]["left"]["decode"] = m_now.decode; // still waiting when it was written
	report["near"]["left"]["mesh"] = m_now.mesh;
	report["far"] = side(m_far);
	report["far"]["tiles"] = m_now.far_chosen;
	Json::Value &series = report["series"] = Json::arrayValue;
	for (const std::vector<double> &row : m_series) {
		Json::Value r = Json::arrayValue;
		for (double v : row)
			r.append(v);
		series.append(r);
	}
	// (only what took a real share of a sample: the rest is noise in the file)
	constexpr double WORTH_MS = 10;
	Json::Value &load = report["load"] = Json::arrayValue;
	for (const Load &l : m_load) {
		Json::Value sample;
		sample["at"] = l.at;
		Json::Value &spent = sample["spent"] = Json::objectValue;
		for (const auto &[what, took] : l.spent)
			if (took >= WORTH_MS)
				spent[what] = took;
		Json::Value &counters = sample["counters"] = Json::objectValue;
		for (const auto &[what, value] : l.counters)
			counters[what] = value;
		load.append(sample);
	}
	std::ostringstream text;
	text << report;
	if (!fs::safeWriteToFile(o.out, text.str()))
		throw std::runtime_error("perf_boot: the report can't be written to " + o.out);
	actionstream << "perf_boot: " << (settled ? "settled" : "not settled by its limit") << ", report in " << o.out << std::endl;
}

namespace {
double ms(u64 ns)
{
	return ns / 1e6;
}

bool watched(const std::string &counter)
{
	for (const char *prefix : { "Frame budget: ", "Send: ", "Mesh asks: ", "Blocks: " })
		if (counter.rfind(prefix, 0) == 0)
			return true;
	return false;
}

std::string pool(const std::string &thread)
{
	size_t end = thread.size();
	while (end > 0 && (std::isdigit((unsigned char)thread[end - 1]) || thread[end - 1] == ' ' || thread[end - 1] == '-' || thread[end - 1] == '#'))
		end--;
	return end == 0 ? thread : thread.substr(0, end);
}

const Ids &ids()
{
	static const Ids id{
		trace::intern("Blocks: to decode [#]"),
		trace::intern("Mesh asks: waiting [#]"),
		trace::intern("Client: meshes to upload [#]"),
		trace::intern("Draw list: drawn [#]"),
		trace::intern("Far view: tiles chosen [#]"),
		trace::intern("Far view: tiles pending [#]"),
		trace::intern("Far view: holes [#]"),
		trace::intern("Far view: stand-ins not ready [#]"),
		trace::intern("Far view: stand-ins in sight [#]"),
		trace::intern("Far view: tiles in sight [#]"),
	};
	return id;
}
} // namespace

} // namespace boot
