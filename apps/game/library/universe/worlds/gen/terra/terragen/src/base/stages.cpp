// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/terragen/src/base/stages.h"
#include <chrono>
#include <stdexcept>

namespace terragen::stages {

namespace {

constexpr int DEEPEST = 32; // stages inside stages (a branch's walk asks for coarser ones)

struct Thread
{
	bool on = false;
	Totals totals;
	int depth = 0;
	Stage stage[DEEPEST];
	uint64_t begun[DEEPEST];
	uint64_t inside[DEEPEST]; // what the stages run inside this one took
};
thread_local Thread t;

uint64_t now()
{
	return (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

} // namespace

void start()
{
	t = Thread{};
	t.on = true;
}

Totals stop()
{
	t.on = false;
	return t.totals;
}

bool on()
{
	return t.on;
}

void count(Count c)
{
	if (t.on)
		t.totals.counts[(size_t)c]++;
}

Timer::Timer(Stage s) :
	m_on(t.on)
{
	if (!m_on)
		return;
	if (t.depth >= DEEPEST)
		throw std::logic_error("terragen stages: nested deeper than DEEPEST");
	t.stage[t.depth] = s;
	t.inside[t.depth] = 0;
	t.begun[t.depth] = now();
	t.depth++;
}

Timer::~Timer()
{
	if (!m_on)
		return;
	t.depth--;
	const uint64_t took = now() - t.begun[t.depth];
	const size_t s = (size_t)t.stage[t.depth];
	t.totals.ns[s] += took - t.inside[t.depth];
	t.totals.calls[s]++;
	if (t.depth > 0)
		t.inside[t.depth - 1] += took;
}

} // namespace terragen::stages
