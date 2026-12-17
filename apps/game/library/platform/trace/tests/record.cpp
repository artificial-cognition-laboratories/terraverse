// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"
#include "library/platform/trace/trace.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>

// The recorder is the process's: each case names what it records uniquely, and reads only what it made.

namespace {

// Made before anything records, and recording as the process exits: as terragen's cached worlds report their
// memory when the cache is torn down. The recorder must still be there (a crash at exit, if it isn't).
struct LastToGo
{
	LastToGo() = default;
	LastToGo(const LastToGo &) = delete;
	LastToGo &operator=(const LastToGo &) = delete;
	LastToGo(LastToGo &&) = delete;
	LastToGo &operator=(LastToGo &&) = delete;
	~LastToGo()
	{
		trace::owned("Tests: at exit", 1, 1);
		trace::count("tests.at_exit", 1, trace::Fold::Sum);
		trace::mark("tests", "at exit", 0, 0);
		const trace::Zone zone(trace::intern("tests.at_exit"));
	}
};
const LastToGo last_to_go; // NOLINT(cppcoreguidelines-avoid-non-const-global-variables): the case under test

// The newest frame kept, after marking one.
trace::Frame endFrame()
{
	trace::frame();
	const auto frames = trace::framesSince(0);
	REQUIRE(!frames.empty());
	return frames.back();
}

double counted(const trace::Frame &frame, const char *name)
{
	const u32 id = trace::intern(name);
	auto it = std::find_if(frame.counters.begin(), frame.counters.end(), [&](const auto &c) { return c.first == id; });
	REQUIRE(it != frame.counters.end());
	return it->second;
}

} // namespace

TEST_CASE("a frame folds each counter its own way, and keeps its unit apart")
{
	endFrame(); // what earlier cases reported goes into a frame of its own
	trace::count("tests.sum [#]", 2, trace::Fold::Sum);
	trace::count("tests.sum [#]", 3, trace::Fold::Sum);
	trace::count("tests.mean", 2, trace::Fold::Mean);
	trace::count("tests.mean", 4, trace::Fold::Mean);
	trace::count("tests.max", 5, trace::Fold::Max);
	trace::count("tests.max", 1, trace::Fold::Max);
	trace::count("tests.last", 5, trace::Fold::Last);
	trace::count("tests.last", 1, trace::Fold::Last);
	const trace::Frame frame = endFrame();
	CHECK(counted(frame, "tests.sum") == 5);
	CHECK(counted(frame, "tests.mean") == 3);
	CHECK(counted(frame, "tests.max") == 5);
	CHECK(counted(frame, "tests.last") == 1);
	CHECK(trace::unitOf(trace::intern("tests.sum")) == "#");
	// the next frame starts empty
	const trace::Frame next = endFrame();
	CHECK(std::none_of(next.counters.begin(), next.counters.end(),
			[&](const auto &c) { return c.first == trace::intern("tests.sum"); }));
}

TEST_CASE("frames run on by one, and framesSince gives only the newer")
{
	const trace::Frame a = endFrame();
	const trace::Frame b = endFrame();
	CHECK(b.id == a.id + 1);
	CHECK(b.start == a.end);
	const auto newer = trace::framesSince(a.id);
	REQUIRE(newer.size() == 1);
	CHECK(newer.front().id == b.id);
}

TEST_CASE("a frame totals the messages it moved, by type and direction")
{
	endFrame();
	trace::net::message({ .dir = trace::net::Dir::In, .command = 7, .channel = 0, .reliable = true, .bytes = 10 });
	trace::net::message({ .dir = trace::net::Dir::In, .command = 7, .channel = 0, .reliable = true, .bytes = 30 });
	trace::net::message({ .dir = trace::net::Dir::Out, .command = 7, .channel = 1, .reliable = false, .bytes = 5 });
	const trace::Frame frame = endFrame();
	auto in = std::find_if(frame.net.begin(), frame.net.end(),
			[](const trace::net::Total &t) { return t.command == 7 && t.dir == trace::net::Dir::In; });
	REQUIRE(in != frame.net.end());
	CHECK(in->count == 2);
	CHECK(in->bytes == 40);
	CHECK(in->largest == 30);
}

TEST_CASE("an incoming message's kind is an event the first time after Connecting")
{
	trace::net::event("Connecting");
	const u64 since = trace::net::eventsSince(0).back().seq;
	trace::net::message({ .dir = trace::net::Dir::In, .command = 42, .channel = 0, .reliable = true, .bytes = 1 });
	trace::net::message({ .dir = trace::net::Dir::In, .command = 42, .channel = 0, .reliable = true, .bytes = 1 });
	const auto events = trace::net::eventsSince(since);
	CHECK(std::count_if(events.begin(), events.end(), [](const trace::net::Event &e) { return e.command == 42; }) == 1);
}

TEST_CASE("marks are kept in order, a Marking spanning its scope")
{
	const auto before = trace::marksSince(0);
	const u64 seq = before.empty() ? 0 : before.back().seq;
	{
		const trace::Marking whole("tests", "whole");
		trace::Stages stages("tests");
		stages.next("first");
		stages.next("second");
	}
	const auto marks = trace::marksSince(seq);
	REQUIRE(marks.size() == 3);
	CHECK(marks[0].what == "first");
	CHECK(marks[1].what == "second");
	CHECK(marks[0].end == marks[1].start);
	CHECK(marks[2].what == "whole");
}

TEST_CASE("an owner's latest figure is kept until it's disowned")
{
	trace::owned("Tests: things", 100, 2);
	trace::owned("Tests: things", 300, 3, trace::Where::Gpu);
	auto find = [] {
		const auto all = trace::owners();
		auto it = std::find_if(all.begin(), all.end(), [](const trace::Owned &o) { return o.name == "Tests: things"; });
		return it == all.end() ? std::optional<trace::Owned>() : *it;
	};
	REQUIRE(find());
	CHECK(find()->bytes == 300);
	CHECK(find()->where == trace::Where::Gpu);
	trace::disowned("Tests: things");
	CHECK(!find());
}

TEST_CASE("the report is written to disk, or says why it wasn't")
{
	endFrame();
	const auto dir = std::filesystem::temp_directory_path() / "terraverse-trace-tests";
	std::filesystem::remove_all(dir);
	const auto written = trace::report::write((dir / "last.md").string());
	REQUIRE(written);
	CHECK(std::filesystem::file_size(dir / "last.md") > 0);

	// a file where its folder should be
	std::ofstream(dir / "blocked").put('x');
	const auto refused = trace::report::write((dir / "blocked" / "last.md").string());
	REQUIRE(!refused);
	CHECK(refused.error().entry->code == "TERRA-TRACE-001");
	std::filesystem::remove_all(dir);
}
