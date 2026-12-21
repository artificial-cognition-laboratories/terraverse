// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "library/platform/trace/trace.h"
#include "src/client/app/shell/host/gpu.h"
#include "src/client/app/shell/host/memory.h"
#include "src/client/app/shell/host/perf_report.h"
#include "src/engine/platform/system/filesys.h"
#include <chrono>
#include <fstream>
#include <sstream>
#include <thread>


namespace {

std::string read(const std::string &path)
{
	std::ifstream in(path);
	std::stringstream text;
	text << in.rdbuf();
	return text.str();
}

} // namespace

TEST_CASE("Memory: memory is sampled and reported")
{
	unit::Scratch scratch;
	const std::string dir = scratch.path() + DIR_DELIM "terraverse-memory-test";
	trace::owned("Test: things", 3'000'000, 7);
	{
		shell::Memory memory({ dir });
		// the first sample at once, the next a second on
		std::this_thread::sleep_for(std::chrono::milliseconds(1300));
		const shell::Memory::Since got = memory.since(0);
		CHECK(got.samples.size() >= 2);
		CHECK(got.newest >= 2);
		const Json::Value &first = got.samples[0];
#ifdef __linux__
		CHECK(first["processes"].size() >= 1);
		CHECK(first["processes"][0]["role"].asString() == "engine");
		CHECK(first["processes"][0]["private"].asUInt64() > 0);
		CHECK(first["heap"].asUInt64() > 0);
		CHECK(first["total"].asUInt64() > 0);
#endif
		// the card, where NVIDIA's driver is: read on the first (dear) sample
		if (shell::Gpu::open()) {
			CHECK(first["gpuTotal"].asUInt64() > 0);
			CHECK(first["gpuFree"].asUInt64() <= first["gpuTotal"].asUInt64());
		}
		bool found = false;
		for (const Json::Value &o : first["owners"])
			found |= o["name"].asString() == "Test: things" && o["bytes"].asUInt64() == 3'000'000 && o["count"].asUInt64() == 7;
		CHECK(found);
		// nothing newer than the newest
		CHECK(memory.since(got.newest).samples.empty());

		const std::string path = memory.report();
		const std::string summary = read(path + DIR_DELIM "summary.md");
		CHECK(summary.find("# Memory report") != std::string::npos);
		CHECK(summary.find("owner: Test: things") != std::string::npos);
		CHECK(summary.find("heap: unaccounted") != std::string::npos);
		const std::string lines = read(path + DIR_DELIM "samples.jsonl");
		CHECK(lines.find("\"what\":\"owner\"") != std::string::npos);
		CHECK(lines.find("\"name\":\"Test: things\"") != std::string::npos);
	}
	trace::disowned("Test: things");
}

TEST_CASE("Memory: the performance report is written")
{
	unit::Scratch scratch;
	const std::string dir = scratch.path() + DIR_DELIM "terraverse-perf-test";
	const std::string path = shell::perf_report::write(dir);
	CHECK(read(path + DIR_DELIM "summary.md").find("# Performance report") != std::string::npos);
	CHECK(fs::PathExists(path + DIR_DELIM "frames.jsonl"));
	CHECK(fs::PathExists(path + DIR_DELIM "spans.jsonl"));
	CHECK(read(path + DIR_DELIM "trace.json").find("traceEvents") != std::string::npos);
}
