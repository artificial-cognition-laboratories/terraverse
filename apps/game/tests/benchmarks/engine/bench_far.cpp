// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/benchmarks/perf.h"

#include "tests/unit/far_fixtures.h"
#include "src/engine/build/make/surface/horizon.h"
#include "src/engine/build/make/surface/terrain.h"
#include "src/engine/build/make/surface/tiling.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"
#include <algorithm>
#include <cmath>
#include <vector>

using namespace far;

/*
	What a far tile costs the worker that makes it (src/engine/build/make/surface, sprint 149), on the default world
	(8192 round, the fixtures' horizon): the tiles over a fixed point of its land (the finest mostly land) at each of four levels, built
	whole and sketched (the rough stand-in it's drawn as till it's built), the same tile again each run (its
	region's caches warm, what a tile costs once its neighbours are made: test_far_cost's "build again"). A result
	is per tile.
*/

namespace {

constexpr s32 LEVELS[] = { 0, 2, 4, 6 };

// The tile at `level` whose middle is nearest a point on the planet (blocks from its centre)
TileKey under(const Tiling &tiling, const Tiling::Vec &point, s32 level)
{
	const auto away = [&](const TileKey &k) {
		const Tiling::Vec m = tiling.middle(k);
		return std::hypot(m.x - point.x, m.y - point.y, m.z - point.z);
	};
	TileKey key = *std::min_element(tiling.roots().begin(), tiling.roots().end(),
			[&](const TileKey &a, const TileKey &b) { return away(a) < away(b); });
	const auto child = [](const TileKey &k, s32 c) { return TileKey{ k.level - 1, k.x * 2 + (c & 1), k.z * 2 + (c >> 1), k.face }; };
	while (key.level > level) {
		TileKey best = child(key, 0);
		for (s32 c = 1; c < 4; c++)
			if (away(child(key, c)) < away(best))
				best = child(key, c);
		key = best;
	}
	return key;
}

size_t landOf(const Tile &tile)
{
	size_t land = 0;
	for (const Cell &c : tile.cells)
		land += !c.space && c.ground >= c.water;
	return land;
}

} // namespace

BENCH("far: a tile built and sketched, by level")
{
	const Horizon h = fixtures::horizon();
	const planet::Atlas atlas(fixtures::ATLAS);
	const Generator gen(h, atlas, planet::Atlas::HOME);
	const Tiling tiling(atlas.body(planet::Atlas::HOME));
	const double sea = fixtures::ATLAS.radius + h.water_level + 1;

	// the first place along a fixed great circle where the finest tile is mostly land; each level's tile is the one over it
	Tiling::Vec point{};
	bool found = false;
	for (int p = 0; p < 40 && !found; p++) {
		const double a = 0.05 + p * 0.37;
		point = { sea * std::cos(a), 0, sea * std::sin(a) };
		const Tile t = gen.build(under(tiling, point, 0));
		found = landOf(t) * 2 > t.cells.size();
	}
	REQUIRE(found);

	for (const s32 level : LEVELS) {
		const std::optional<TileKey> key = under(tiling, point, level);
		const std::string name = "L" + std::to_string(level);

		size_t land = 0;
		perf::measure("far.build." + name, [&] {
			const Tile tile = gen.build(*key);
			land = landOf(tile);
			perf::keep(land);
		}, { .unit = "tile", .epochs = level == 0 ? 3u : 5u });
		CHECK(land > 0);

		perf::measure("far.sketch." + name, [&] {
			const Tile tile = gen.sketch(*key);
			land = landOf(tile);
			perf::keep(land);
		}, { .unit = "tile", .epochs = level == 0 ? 3u : 5u });
		CHECK(land > 0);
	}
}
