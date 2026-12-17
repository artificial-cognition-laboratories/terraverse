// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"
#include "library/platform/trace/trace.h"
#include <algorithm>
#include <thread>

// The recorder is the process's: each case names what it records uniquely, and reads only what it made.

namespace {

struct Spot
{
};

// The track of the thread called `name`, from every thread's zones in [from, to].
const trace::Track *trackOf(const std::vector<trace::Track> &tracks, const std::string &name)
{
	auto it = std::find_if(tracks.begin(), tracks.end(), [&](const trace::Track &t) { return t.thread == name; });
	return it == tracks.end() ? nullptr : &*it;
}

} // namespace

TEST_CASE("a name interns to one id, its unit dropped")
{
	const u32 id = trace::intern("tests.intern");
	CHECK(trace::intern("tests.intern") == id);
	CHECK(trace::intern("tests.intern [us]") == id);
	CHECK(trace::intern("tests.intern [us] [us]") == id);
	CHECK(trace::nameOf(id) == "tests.intern");
	CHECK(trace::intern("tests.other") != id);
}

TEST_CASE("a type's zone name is its class's own, without namespaces")
{
	CHECK(trace::nameOf(trace::internType(typeid(Spot))) == "Spot");
}

TEST_CASE("a zone is recorded on its thread, nested ones deeper")
{
	trace::nameThread("tests.zones");
	const u64 from = trace::now();
	{
		TF_ZONE("tests.outer");
		TF_ZONE("tests.inner");
	}
	const auto tracks = trace::between(from, trace::now());
	const trace::Track *mine = trackOf(tracks, "tests.zones");
	REQUIRE(mine);
	const u32 outer = trace::intern("tests.outer"), inner = trace::intern("tests.inner");
	auto find = [&](u32 name) {
		return std::find_if(mine->spans.begin(), mine->spans.end(), [&](const trace::Span &s) { return s.name == name; });
	};
	REQUIRE(find(outer) != mine->spans.end());
	REQUIRE(find(inner) != mine->spans.end());
	CHECK(find(inner)->depth == find(outer)->depth + 1);
	CHECK(find(outer)->start <= find(inner)->start);
	CHECK(find(inner)->end <= find(outer)->end);
}

TEST_CASE("threads of one name are numbered, each its own track")
{
	const u64 from = trace::now();
	auto work = [] {
		trace::nameThread("tests.worker");
		TF_ZONE("tests.work");
	};
	std::thread a(work);
	a.join();
	std::thread b(work);
	b.join();
	const auto tracks = trace::between(from, trace::now());
	CHECK(trackOf(tracks, "tests.worker"));
	CHECK(trackOf(tracks, "tests.worker 2"));
}
