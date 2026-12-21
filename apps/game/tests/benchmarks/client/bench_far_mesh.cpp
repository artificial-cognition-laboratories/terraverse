// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/benchmarks/perf.h"

#include "tests/unit/far_fixtures.h"
#include "src/client/views/game/far/bake/palette.h"
#include "src/client/views/game/far/land/mesh.h"
#include "src/engine/build/make/surface/horizon.h"
#include "src/engine/runtime/state/map/light/light.h"
#include "src/engine/build/make/surface/terrain.h"
#include "src/engine/build/make/surface/tiling.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"
#include <algorithm>
#include <cmath>

using namespace far;

/*
	What the client's far view costs a tile it's been sent (sprint 148): the tile's cells turned into triangles
	(far::mesh) and laid onto the planet (far::place), on the default world's land at the finest and a coarse
	level, in the fixtures' flat grey palette. The tile is built once, outside what's timed. A result is per tile.
*/

namespace {

Palette grey(const Content &content)
{
	Palette p;
	for (content_t id : blocksIn(content)) {
		Palette::Look l{};
		l.face.fill(video::SColorf(0.5f, 0.5f, 0.5f, 1));
		l.tinted.fill(false);
		l.tints = { video::SColorf(1, 1, 1, 1) };
		l.over_black = video::SColorf(0.5f, 0.5f, 0.5f, 1);
		l.clarity = 0;
		p.add(id, l);
	}
	return p;
}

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

size_t triangles(const Mesh &m)
{
	size_t n = 0;
	for (const Mesh::Part &part : m.parts)
		n += part.indices.size() / 3;
	return n;
}

} // namespace

BENCH("far: a tile's mesh and its place on the planet")
{
	set_light_curve(1.0f); // (tiles are lit by it, as the client sets it)
	const Horizon h = fixtures::horizon();
	const planet::Atlas atlas(fixtures::ATLAS);
	const Generator gen(h, atlas, planet::Atlas::HOME);
	const Tiling tiling(atlas.body(planet::Atlas::HOME));
	const Palette palette = grey(h.content);
	const double sea = fixtures::ATLAS.radius + h.water_level + 1;

	// the same land the build's benchmark reads: the first place on a great circle where the finest tile is mostly land
	Tiling::Vec point{};
	bool found = false;
	for (int p = 0; p < 40 && !found; p++) {
		const double a = 0.05 + p * 0.37;
		point = { sea * std::cos(a), 0, sea * std::sin(a) };
		const Tile t = gen.build(under(tiling, point, 0));
		found = landOf(t) * 2 > t.cells.size();
	}
	REQUIRE(found);

	for (const s32 level : { 0, 4 }) {
		const TileKey key = under(tiling, point, level);
		const Tile tile = gen.build(key);
		const std::string name = "L" + std::to_string(level);

		size_t tris = 0;
		perf::measure("far.mesh." + name, [&] {
			const Mesh m = mesh(tile, palette);
			tris = triangles(m);
			perf::keep(tris);
		}, { .unit = "tile" });
		CHECK(tris > 100);

		Mesh flat = mesh(tile, palette);
		perf::measure("far.place." + name, [&] {
			Mesh m = flat;
			place(tiling, m, key);
			perf::keep(m);
		}, { .unit = "tile" });
		CHECK(triangles(flat) == tris);
	}
}
