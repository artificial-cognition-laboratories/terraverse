// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/platform/trace/src/counters.h"
#include "library/platform/trace/src/detail.h"
#include <algorithm>
#include <unordered_map>

namespace trace {

namespace {

struct Counter
{
	double value = 0;
	u32 reports = 0;
	Fold fold = Fold::Sum;
};

struct Counters
{
	std::mutex lock;
	std::unordered_map<u32, Counter> frame; // this frame's, so far
	std::unordered_map<u32, std::string> units;
};
Counters &counters();

} // namespace

void count(std::string_view name, double value, Fold fold)
{
	std::string_view unit;
	if (!name.empty() && name.back() == ']') {
		if (const size_t open = name.rfind(" ["); open != std::string_view::npos)
			unit = name.substr(open + 2, name.size() - open - 3);
	}
	const u32 id = intern(name); // drops the unit
	Counters &c = counters();
	const std::lock_guard<std::mutex> guard(c.lock);
	if (!unit.empty())
		c.units.try_emplace(id, unit);
	Counter &counter = c.frame[id];
	counter.fold = fold;
	counter.reports++;
	switch (fold) {
	case Fold::Sum:
	case Fold::Mean: counter.value += value; break;
	case Fold::Max: counter.value = counter.reports == 1 ? value : std::max(counter.value, value); break;
	case Fold::Last: counter.value = value; break;
	}
}

std::string unitOf(u32 id)
{
	Counters &c = counters();
	const std::lock_guard<std::mutex> guard(c.lock);
	auto it = c.units.find(id);
	return it == c.units.end() ? "" : it->second;
}

std::vector<std::pair<u32, double>> detail::takeCounters()
{
	Counters &c = counters();
	const std::unique_lock<std::mutex> guard(c.lock, std::try_to_lock);
	if (!guard.owns_lock())
		return {};
	std::vector<std::pair<u32, double>> out;
	out.reserve(c.frame.size());
	for (const auto &[id, counter] : c.frame)
		out.emplace_back(id, counter.fold == Fold::Mean ? counter.value / counter.reports : counter.value);
	c.frame.clear();
	return out;
}

namespace {

Counters &counters()
{
	return detail::forever<Counters>();
}

} // namespace

} // namespace trace
