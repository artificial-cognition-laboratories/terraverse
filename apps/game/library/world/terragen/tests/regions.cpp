// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/world/terragen/tests/support.h"
#include <thread>

// Sprint 141, phase 5: a level's regions are built by whichever thread asks
// first, helped by those waiting, and dropped past a budget. None of that may
// show: the land read on one thread in order, and on eight in the reverse,
// interleaved, is the same, on a world big enough for streams at every level.
TEST_CASE("RegionsAnyThreadAnyOrder" * doctest::test_suite("slow"))
{
	WorldCode code = WorldCode::decode("TF27.dGVycmE");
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
