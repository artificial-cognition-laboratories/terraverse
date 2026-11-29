// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/host/perf_sections.h"
#include <algorithm>
#include <cctype>
#include <iomanip>
#include <map>
#include <sstream>
#include <string>

namespace shell::perf_sections {

namespace {

// A frame whose main thread worked longer than this missed 60 fps by enough to be felt.
constexpr double WORK_MS = 20;
// What a hitch blames: a zone this far over its median, the most of them.
constexpr double OVER_MS = 0.75;
constexpr size_t BLAMED = 5;
constexpr size_t HITCHES = 30;
// Below this p99 a zone's volatility isn't worth reading (idle ones are infinitely volatile).
constexpr double VOLATILE_FLOOR_MS = 0.2;

struct Spread {
	double mean = 0, p50 = 0, p95 = 0, p99 = 0, max = 0;
	size_t n = 0;
};

Spread spreadOf(std::vector<double> values);
std::string ms(double v);
std::string kindOf(const std::string &thread);
std::string groupOf(const std::string &zone);
std::map<std::string, std::vector<double>> perFrame(const std::vector<trace::Frame> &frames, bool main_only);
double workOf(const trace::Frame &f);

} // namespace

void groups(std::ostream &out, const std::vector<trace::Frame> &frames)
{
	out << "\n## Zones a frame, by group\n\n"
		<< "Each zone's time in a frame, every thread of a kind together (a frame it didn't run in counts 0). "
		<< "Volatile is p99 ÷ p50: a zone cheap most frames that sometimes blows up is a stutter. Lines start GZONE.\n";
	std::map<std::string, std::vector<std::pair<std::string, Spread>>> by;
	for (auto &[key, values] : perFrame(frames, false))
		by[groupOf(key.substr(key.find("] ") + 2))].push_back({ key, spreadOf(std::move(values)) });
	for (auto &[group, zones] : by) {
		std::sort(zones.begin(), zones.end(), [](const auto &a, const auto &b) { return a.second.mean > b.second.mean; });
		out << "\n### " << group << "\n\n";
		for (const auto &[key, s] : zones) {
			out << "- GZONE " << key << ": mean " << ms(s.mean) << " · p95 " << ms(s.p95) << " · p99 " << ms(s.p99) << " · max " << ms(s.max);
			if (s.p99 >= VOLATILE_FLOOR_MS)
				out << " · volatile " << std::fixed << std::setprecision(1) << s.p99 / std::max(s.p50, 0.05) << "×";
			out << "\n";
		}
	}
}

void hitches(std::ostream &out, const std::vector<trace::Frame> &frames)
{
	out << "\n## Hitches, by what ran over its usual\n\n"
		<< "Frames whose main thread worked over " << WORK_MS << " ms, each with the main-thread zones that took over "
		<< OVER_MS << " ms more than their median (nested zones show with their parents). Lines start SPIKE; BLAME sums them.\n\n";
	std::map<std::string, double> usual;
	for (auto &[key, values] : perFrame(frames, true))
		usual[key] = spreadOf(std::move(values)).p50;
	std::map<std::string, std::pair<size_t, double>> blame;
	std::vector<std::string> lines;
	for (const trace::Frame &f : frames) {
		const double work = workOf(f);
		if (work < WORK_MS)
			continue;
		std::vector<std::pair<std::string, double>> over;
		for (const trace::Frame::Thread &t : f.threads)
			if (t.thread == "Main")
				for (const auto &[id, took] : t.parts) {
					const std::string name = trace::nameOf(id);
					const double by = took / 1e6 - usual["[Main] " + name];
					if (by >= OVER_MS && name != "Wait")
						over.push_back({ name, by });
				}
		std::sort(over.begin(), over.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
		if (over.size() > BLAMED)
			over.resize(BLAMED);
		std::ostringstream line;
		line << "- SPIKE frame " << f.id << " t=" << ms(f.start / 1e6) << " worked " << ms(work) << ":";
		for (const auto &[name, by] : over) {
			line << " " << name << " +" << ms(by) << ";";
			auto &b = blame[name];
			b.first++;
			b.second += by;
		}
		lines.push_back(line.str());
	}
	if (lines.empty()) {
		out << "None.\n";
		return;
	}
	std::vector<std::pair<std::string, std::pair<size_t, double>>> ranked(blame.begin(), blame.end());
	std::sort(ranked.begin(), ranked.end(), [](const auto &a, const auto &b) { return a.second.second > b.second.second; });
	out << lines.size() << " hitches.\n\n";
	for (const auto &[name, b] : ranked)
		out << "- BLAME " << name << ": in " << b.first << " · over by " << ms(b.second / b.first) << " each, " << ms(b.second) << " in all\n";
	out << "\n";
	// the newest kept, as the debugger's Spikes lists them
	for (size_t i = lines.size() > HITCHES ? lines.size() - HITCHES : 0; i < lines.size(); i++)
		out << lines[i] << "\n";
}

void far(std::ostream &out, const std::vector<trace::Frame> &frames, const std::vector<trace::Track> &tracks)
{
	out << "\n## Far tiles\n\n"
		<< "Each build by level, from the zones the workers still have (the newest seconds), and their counters "
		<< "summed over every frame. Lines start FAR.\n\n";
	std::map<std::string, std::vector<double>> stages;
	for (const trace::Track &track : tracks)
		for (const trace::Span &span : track.spans) {
			const std::string name = trace::nameOf(span.name);
			if (name.rfind("Far tile", 0) == 0)
				stages[name].push_back((span.end - span.start) / 1e6);
		}
	if (stages.empty())
		out << "No far tile built in the spans kept.\n";
	for (auto &[name, values] : stages) {
		const Spread s = spreadOf(std::move(values));
		out << "- FAR " << name << ": n " << s.n << " · total " << ms(s.mean * s.n) << " · p50 " << ms(s.p50) << " · p95 " << ms(s.p95)
			<< " · max " << ms(s.max) << "\n";
	}
	std::map<std::string, double> sums;
	for (const trace::Frame &f : frames)
		for (const auto &[id, value] : f.counters) {
			const std::string &name = trace::nameOf(id);
			if (name.rfind("Far tile:", 0) == 0)
				sums[name] += value;
		}
	if (!sums.empty())
		out << "\n";
	for (const auto &[name, sum] : sums)
		out << "- FAR " << name << ": " << std::fixed << std::setprecision(0) << sum << " in all\n";
}

namespace {

// Every zone's time a frame by "[thread kind] zone", one value a frame (0 where it didn't run).
std::map<std::string, std::vector<double>> perFrame(const std::vector<trace::Frame> &frames, bool main_only)
{
	std::map<std::string, std::vector<double>> out;
	for (size_t i = 0; i < frames.size(); i++)
		for (const trace::Frame::Thread &t : frames[i].threads) {
			if (main_only && t.thread != "Main")
				continue;
			const std::string kind = "[" + kindOf(t.thread) + "] ";
			for (const auto &[id, took] : t.parts) {
				std::vector<double> &v = out[kind + trace::nameOf(id)];
				v.resize(frames.size(), 0.0);
				v[i] += took / 1e6;
			}
		}
	return out;
}

double workOf(const trace::Frame &f)
{
	double wait = 0;
	static const u32 WAIT = trace::intern("Wait");
	for (const trace::Frame::Thread &t : f.threads)
		if (t.thread == "Main")
			for (const auto &[id, took] : t.parts)
				if (id == WAIT)
					wait += took / 1e6;
	return std::max(0.0, (f.end - f.start) / 1e6 - wait);
}

// "Emerge-3" and "MeshUpdate 2" are their kind's (as the debugger's systems.ts)
std::string kindOf(const std::string &thread)
{
	size_t end = thread.size();
	while (end > 0 && std::isdigit((unsigned char)thread[end - 1]))
		end--;
	if (end < thread.size() && end > 0 && (thread[end - 1] == '-' || thread[end - 1] == ' '))
		end--;
	return end == 0 ? thread : thread.substr(0, end);
}

// A zone's group: what comes before its colon ("Far tile: build L3" → "Far tile"), else its first word
std::string groupOf(const std::string &zone)
{
	const size_t colon = zone.find(':');
	if (colon != std::string::npos && colon > 0 && zone.compare(0, 2, "CM") != 0)
		return zone.substr(0, colon);
	const size_t space = zone.find(' ');
	return space == std::string::npos ? zone : zone.substr(0, space);
}

Spread spreadOf(std::vector<double> values)
{
	Spread s;
	s.n = values.size();
	if (values.empty())
		return s;
	std::sort(values.begin(), values.end());
	double total = 0;
	for (double v : values)
		total += v;
	const auto at = [&](size_t pct) { return values[std::min(values.size() - 1, values.size() * pct / 100)]; };
	s.mean = total / values.size();
	s.p50 = at(50);
	s.p95 = at(95);
	s.p99 = at(99);
	s.max = values.back();
	return s;
}

std::string ms(double v)
{
	std::ostringstream out;
	out << std::fixed << std::setprecision(v >= 100 ? 0 : v >= 1 ? 2 : 3) << v << " ms";
	return out.str();
}

} // namespace

} // namespace shell::perf_sections
