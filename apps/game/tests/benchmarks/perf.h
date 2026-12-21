// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

/*
	The game's benchmarks (tests/benchmarks, README.md): how fast a system runs on a fixed input, measured by
	nanobench (warm-up, as many runs as a stable median needs) and kept against a budget that only tightens
	(budgets.json, `bun perf`).

	A benchmark is a doctest case, BENCH("far: a level-2 tile of mountains"), that measures one thing or a few:

		BENCH("terragen: columns of the default world")
		{
			const auto world = fixture();                  // made once, outside what's timed
			perf::measure("terragen.column", [&] { perf::keep(world.column(x++, z)); });
		}

	Each measure is a result named by its key (system.what, unique across the benchmarks): its median time a
	run, the spread, and, where the machine lets a process read its own counters (Linux), the instructions
	and cycles a run takes. Instructions are what a budget holds best: the machine's other work barely moves
	them, where time moves with every build and agent sharing it. Results go to stdout as a table and, when
	PERF_OUT names a file, a JSON line each to it (run.ts reads them).

	A BENCH is skipped unless asked (--no-skip): the benchmarks run only when perf is the question, never in
	a test run, whichever binary holds them.
*/
#include "library/vendors/doctest/doctest.h"
#include "library/vendors/nanobench/nanobench.h"

#include <cstdint>
#include <functional>
#include <string>

#define BENCH(name) TEST_CASE(name * doctest::test_suite("bench") * doctest::skip())

namespace perf {

struct Opts
{
	uint64_t batch = 1;     // what one run does, counted (a run meshing 16 blocks: 16), so the result is per one
	uint64_t min_runs = 0;  // at least this many runs (a slow run: nanobench may otherwise take very few)
	std::string unit = "op"; // what batch counts
	uint64_t epochs = 0;    // how many times it's measured (0: nanobench's 11); a run of seconds wants few
};

// Measures `run` as `key`, records the result and returns its median ms per unit.
double measure(const std::string &key, const std::function<void()> &run, const Opts &opts = {});

// What a run computes, kept so the compiler can't drop the work that made it.
template <typename T> inline void keep(T &&value)
{
	ankerl::nanobench::doNotOptimizeAway(value);
}

} // namespace perf
