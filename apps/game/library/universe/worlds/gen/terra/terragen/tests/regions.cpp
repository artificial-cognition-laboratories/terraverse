// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/terragen/tests/support.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/stages.h"
#include <filesystem>
#include <random>
#include <thread>

// Sprint 141, phase 5: a level's regions are built by whichever thread asks
// first, helped by those waiting, and dropped past a budget. None of that may
// show: the land read on one thread in order, and on eight in the reverse,
// interleaved, is the same, on a world big enough for streams at every level.
TEST_CASE("RegionsAnyThreadAnyOrder" * doctest::test_suite("slow"))
{
	WorldCode code = WorldCode::decode("TF30.dGVycmE");
	code.size = 628320;
	// patches round a few land cells, columns a block apart and 37 apart
	// (so reads cross many regions of every level, and some are dropped)
	std::vector<Place> at;
	{
		const World w(code);
		const Grid &g = w.grid();
		int patches = 0;
		for (int32_t c = 0; c < g.size() && patches < 4; c += 1499) {
			if (g.base[c] <= 0)
				continue;
			patches++;
			const Dir d = gridSphere().centre(c);
			const fix u0 = map::u(d), v0 = map::v(d);
			for (int32_t a = 0; a < 24; a++)
				for (int32_t b = 0; b < 24; b++) {
					const int32_t step = a < 12 && b < 12 ? 1 : 37;
					at.push_back(map::place(u0 + ratio(a * step, code.size), v0 + ratio(b * step, code.size)));
				}
		}
		REQUIRE_EQ(patches, 4);
	}
	using Seen = std::tuple<int64_t, int64_t, int, int>;
	const auto read = [](const World &w, const Place &p) {
		const Ground g = w.ground(p, w.sunlight(p, std::nullopt));
		return Seen{ g.terrain, g.water, (int)g.kind, (int)g.column.biome };
	};
	std::vector<Seen> one(at.size()), many(at.size());
	{
		const World w(code);
		for (size_t k = 0; k < at.size(); k++)
			one[k] = read(w, at[k]);
	}
	{
		const World w(code);
		constexpr size_t THREADS = 8;
		std::vector<std::thread> crew;
		for (size_t t = 0; t < THREADS; t++)
			crew.emplace_back([&, t] {
				for (size_t k = at.size() - 1 - t; k < at.size(); k -= THREADS)
					many[k] = read(w, at[k]);
			});
		for (std::thread &t : crew)
			t.join();
	}
	size_t differ = 0;
	for (size_t k = 0; k < at.size(); k++)
		differ += one[k] != many[k];
	CHECK_EQ(differ, 0u);
}

// Sprint 151: a region kept is the region built. The land read where every region's grown (and kept), and again by
// a new world reading them all back, is the same to the bit; the second reads, and builds none.
TEST_CASE("RegionsKept" * doctest::test_suite("slow"))
{
	namespace fs = std::filesystem;
	const fs::path dir = fs::temp_directory_path() / ("terragen-kept-" + std::to_string(std::random_device{}()));
	keepGridsIn(dir.string(), "kept-test", "kept-test", Keep::Land);
	WorldCode code = WorldCode::decode("TF30.dGVycmE");
	code.size = 628320;
	std::vector<Place> at;
	using Seen = std::tuple<int64_t, int64_t, int, int, int64_t>;
	const auto read = [](const World &w, const Place &p) {
		const Ground g = w.ground(p, w.sunlight(p, std::nullopt));
		return Seen{ g.terrain, g.water, (int)g.kind, (int)g.column.biome, (int64_t)g.stream_cells };
	};
	std::vector<Seen> built, kept;
	stages::Totals grown, read_back;
	{
		const World w(code);
		const Grid &g = w.grid();
		int patches = 0;
		for (int32_t c = 0; c < g.size() && patches < 3; c += 1777) {
			if (g.base[c] <= 0)
				continue;
			patches++;
			const Dir d = gridSphere().centre(c);
			const fix u0 = map::u(d), v0 = map::v(d);
			for (int32_t a = 0; a < 20; a++)
				for (int32_t b = 0; b < 20; b++) {
					const int32_t step = a < 10 && b < 10 ? 1 : 29;
					at.push_back(map::place(u0 + ratio(a * step, code.size), v0 + ratio(b * step, code.size)));
				}
		}
		REQUIRE_EQ(patches, 3);
		stages::start();
		for (const Place &p : at)
			built.push_back(read(w, p));
		grown = stages::stop();
	}
	{
		const World w(code);
		stages::start();
		for (const Place &p : at)
			kept.push_back(read(w, p));
		read_back = stages::stop();
	}
	keepGridsIn(TERRAGEN_TEST_GRIDS, TERRAGEN_SOURCES, GRID_SOURCES);
	std::error_code gone;
	fs::remove_all(dir, gone);
	size_t differ = 0;
	for (size_t k = 0; k < at.size(); k++)
		differ += built[k] != kept[k];
	CHECK_EQ(differ, 0u);
	const auto calls = [](const stages::Totals &t, stages::Stage s) { return t.calls[(size_t)s]; };
	CHECK(calls(grown, stages::Stage::StreamsIndex) > 0);
	CHECK_EQ(calls(read_back, stages::Stage::StreamsIndex), 0u);
	CHECK(calls(read_back, stages::Stage::StreamsKept) > 0);
	note() << "RegionsKept: " << calls(grown, stages::Stage::StreamsIndex) << " regions grown in " << grown.ns[(size_t)stages::Stage::StreamsIndex] / 1e6
		   << " ms (their own work), read back in " << read_back.ns[(size_t)stages::Stage::StreamsKept] / 1e6 << " ms" << std::endl;
}
