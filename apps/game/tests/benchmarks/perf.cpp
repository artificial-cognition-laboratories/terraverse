// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#define ANKERL_NANOBENCH_IMPLEMENT
#include "tests/benchmarks/perf.h"

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {

void record(const std::string &key, const ankerl::nanobench::Result &r, const perf::Opts &opts);

} // namespace

double perf::measure(const std::string &key, const std::function<void()> &run, const Opts &opts)
{
	using namespace std::chrono_literals;
	ankerl::nanobench::Bench bench;
	bench.title(key).unit(opts.unit).batch(opts.batch).warmup(3).minEpochTime(10ms).performanceCounters(true);
	if (opts.epochs > 0)
		bench.epochs(opts.epochs);
	if (opts.min_runs > 0)
		bench.minEpochIterations(opts.min_runs);
	bench.run(key, run);
	const ankerl::nanobench::Result &r = bench.results().front();
	record(key, r, opts);
	return r.median(ankerl::nanobench::Result::Measure::elapsed) * 1e3 / (double)opts.batch;
}

namespace {

// A JSON line to PERF_OUT: the key, its median ms a unit, the spread (relative median absolute error), and the
// counters this machine gave (-1 where none: a counter a process may not read)
void record(const std::string &key, const ankerl::nanobench::Result &r, const perf::Opts &opts)
{
	const char *out = std::getenv("PERF_OUT");
	if (!out || !*out)
		return;
	using M = ankerl::nanobench::Result::Measure;
	const double per = (double)opts.batch; // (nanobench's medians are a run's; a result is a unit's)
	const auto counted = [&](M m) { return r.has(m) ? r.median(m) / per : -1.0; };
	std::ofstream file(out, std::ios::app);
	if (!file)
		throw std::runtime_error(std::string("perf: can't write ") + out);
	file.precision(9);
	file << "{\"key\":\"" << key << "\",\"unit\":\"" << opts.unit << "\",\"ms\":" << r.median(M::elapsed) * 1e3 / per
	     << ",\"spread\":" << r.medianAbsolutePercentError(M::elapsed) << ",\"instructions\":" << counted(M::instructions)
	     << ",\"cycles\":" << counted(M::cpucycles) << ",\"branch_misses\":" << counted(M::branchmisses) << "}\n";
}

} // namespace
