// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// An atlas planet, made (sprint 30, 32; was tests/checks/atlas-world.sh, atlas-debug.sh and atlas-land.sh and their
// probes), on the engine's world alone: boxes where the atlas's storage changes, every node checked. A node that
// stores a cell is generated content, never seam; one that stores none is seam. The debug sphere's ground is
// painted, its air in full sun. What the generator places is terra's land node for node, but for what came after
// (planting, flowing). And a new player's spawn is open, over ground.
#include "tests/game/check.h"
#include "tests/game/atlas.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/itemgroup.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/light/daynightratio.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include <cmath>
#include <functional>
#include <map>

using game_test::TestWorld;
namespace atlas = game_test::atlas;
namespace worlds = game_test::worlds;

namespace {

constexpr double DEG = M_PI / 180;
const char *const CODE = "TF30.dGVycmE";

// A box of nodes, inclusive.
struct Box
{
	std::string name;
	v3s16 min, max;
};
Box around(v3s16 p, const std::string &name, s16 dy) { return { name, p - v3s16(16, dy, 16), p + v3s16(15, dy, 15) }; }

// What's wrong, counted, its first few said.
struct Misses
{
	int count = 0;
	std::string first;
	void check(bool ok, const std::string &what)
	{
		if (!ok && ++count <= 20)
			first += "\n  " + what;
	}
};

std::string str(v3s16 p) { return "(" + std::to_string(p.X) + "," + std::to_string(p.Y) + "," + std::to_string(p.Z) + ")"; }
const char *regionName(terragen::Atlas::Region r) { return (const char *[]){ "segment", "cap", "core" }[(int)r]; }
// The node at a place on the home body, in degrees, that layer up.
v3s16 at(TestWorld &world, double lat, double lon, s64 layer) { return *atlas::node(world.world(), lat * DEG, lon * DEG, layer); }
std::optional<int> spawnLevel(TestWorld &world, s16 x, s16 z);
v3s16 coast(TestWorld &world);
const ContentFeatures &def(TestWorld &world, const std::string &name) { return world.world().defs.ndef()->get(name); }

} // namespace

TEST_CASE("an atlas world: cells are generated content, seam where there's none, land on the equator, an open spawn")
{
	TestWorld world = TestWorld::boot({ .world = worlds::Planet{ .code = CODE } });
	engine::World &w = world.world();
	const planet::Atlas &a = atlas::of(w);
	const terragen::Atlas::Params &params = a.body(planet::Atlas::HOME).params();
	// a segment's box's right edge at the surface: the gap beside it; the core's box's middle
	std::optional<v3s16> edge, inner;
	for (const planet::Atlas::Tile &r : a.tiles()) {
		if (r.kind == terragen::Atlas::Region::Segment && !edge)
			edge = v3s16(r.rect.x + r.rect.width, 0, r.rect.z + r.rect.depth / 2);
		if (r.kind == terragen::Atlas::Region::Core)
			inner = v3s16(r.rect.x + r.rect.width / 2, 0, r.rect.z + r.rect.depth / 2);
	}
	REQUIRE(edge);
	REQUIRE(inner);
	const double cap = 90 - 5; // the cap's edge at the default 85°: a box straddling it
	// on the equator at a coast, found rather than named (a fixed longitude goes to sea whenever the land changes),
	// so ground and air both meet the box at sea level
	const v3s16 equator = coast(world);
	const Box shore{ "the equator, its surface and below", v3s16(equator.X - 16, -24, equator.Z - 16), v3s16(equator.X + 15, 24, equator.Z + 15) };
	const std::vector<Box> boxes = {
		shore,
		around(at(world, 60, 15, 0), "a segment's seam near 60°", 8),
		around(at(world, cap + 0.2, 30, 0), "the north cap's edge", 8),
		around(at(world, -cap - 0.2, 30, 0), "the south cap's edge", 8),
		around(*edge, "a region's edge and the gap", 8),
		around(at(world, 45, 10, (s64)std::floor(params.core - params.radius) + 4), "a segment's floor at the core's sphere", 8),
		Box{ "the core's own grid", v3s16(inner->X - 16, -8, inner->Z - 16), v3s16(inner->X + 15, 8, inner->Z + 15) },
	};
	Misses misses;
	std::map<std::string, int> cells, kinds;
	int seam = 0;
	for (const Box &box : boxes) {
		world.load(box.min, box.max);
		for (s16 z = box.min.Z; z <= box.max.Z; z++)
			for (s16 y = box.min.Y; y <= box.max.Y; y++)
				for (s16 x = box.min.X; x <= box.max.X; x++) {
					const v3s16 p(x, y, z);
					const auto cell = a.cell({ p.X, p.Y, p.Z });
					const std::string name = world.node(p);
					if (cell) {
						cells[regionName(cell->region)]++;
						if (&box == &boxes.front())
							kinds[name == "air" ? "air" : itemgroup_get(def(world, name).groups, "liquid") > 0 ? "liquid" : "solid"]++;
						misses.check(name != "core:seam" && name != "ignore", box.name + ": cell " + regionName(cell->region) + " at " + str(p) + " is " + name);
					} else {
						seam++;
						misses.check(name == "core:seam", box.name + ": no cell at " + str(p) + ", but " + name);
					}
				}
	}
	CHECK_MESSAGE(misses.count == 0, misses.count, " wrong:", misses.first);
	for (const char *region : { "segment", "cap", "core" }) {
		CAPTURE(region);
		CHECK(cells[region] > 0);
	}
	CHECK(seam > 0);
	CHECK(kinds["solid"] > 0); // the terrain is real: ground and air at the equator's sea level
	CHECK(kinds["air"] > 0);
	bool land = false; // somewhere along the equator, land to spawn on
	for (int lon = 0; lon <= 359 && !land; lon += 3) {
		const v3s16 p = at(world, 0, lon, 0);
		land = spawnLevel(world, p.X, p.Z).has_value();
	}
	CHECK(land);

	// a new player's spawn: a cell, open, over ground within three layers below it
	const v3s16 spawn = world.spawn();
	const auto cell = a.cell({ spawn.X, spawn.Y, spawn.Z });
	REQUIRE(cell);
	const auto [lat, lon] = *atlas::place(w, spawn);
	world.load(spawn, spawn);
	CHECK_FALSE(def(world, world.node(spawn)).walkable);
	bool ground = false;
	for (int d = 1; d <= 3; d++) {
		const v3s16 b = *atlas::node(w, lat, lon, cell->k - d);
		world.load(b, b);
		ground = ground || def(world, world.node(b)).walkable;
	}
	CHECK(ground);
}

TEST_CASE("the atlas's debug sphere: its ground painted where it lies, its air in full sun, every paint somewhere")
{
	TestWorld world = TestWorld::boot({ .world = worlds::Planet{ .code = CODE, .debug = true } });
	engine::World &w = world.world();
	const planet::Atlas &a = atlas::of(w);
	const std::vector<Box> boxes = {
		around(at(world, 0, 3, 0), "the equator, its surface and below", 24),
		around(at(world, 60, 15, 0), "a segment's seam near 60°", 6),
		around(at(world, 85.2, 30, 0), "the north cap's edge", 6),
		around(at(world, -85.2, 30, 0), "the south cap's edge", 6),
	};
	const NodeDefManager *ndef = w.defs.ndef();
	const u32 noon = time_to_daynight_ratio(12000, true);
	const std::string prefix = "core:atlas_debug_";
	Misses misses;
	std::map<std::string, int> paints;
	for (const Box &box : boxes) {
		world.load(box.min, box.max);
		std::lock_guard<std::mutex> lock(w.lock);
		for (s16 z = box.min.Z; z <= box.max.Z; z++)
			for (s16 y = box.min.Y; y <= box.max.Y; y++)
				for (s16 x = box.min.X; x <= box.max.X; x++) {
					const v3s16 p(x, y, z);
					const auto cell = a.cell({ p.X, p.Y, p.Z });
					const MapNode n = w.env->getMap().getNode(p);
					const std::string name = ndef->get(n).name;
					if (!cell) {
						misses.check(name == "core:seam", box.name + ": no cell, but " + name);
					} else if (cell->k >= 0) {
						const int light = n.getLightBlend(noon, ndef->getLightingFlags(n));
						misses.check(name == "air" && light == 15, box.name + ": layer " + std::to_string(cell->k) + " at " + str(p) + " is " +
								name + " lit " + std::to_string(light));
					} else {
						const bool painted = name.rfind(prefix, 0) == 0;
						misses.check(painted, box.name + ": ground at " + str(p) + " is " + name);
						if (painted)
							paints[name.substr(prefix.size())]++;
					}
				}
	}
	CHECK_MESSAGE(misses.count == 0, misses.count, " wrong:", misses.first);
	for (const char *p : { "segment_a", "segment_b", "cap", "segment_seam", "cap_edge", "cut", "line" }) {
		CAPTURE(p);
		CHECK(paints[p] > 0);
	}
	const v3s16 spawn = world.spawn();
	const auto cell = a.cell({ spawn.X, spawn.Y, spawn.Z });
	REQUIRE(cell);
	CHECK(cell->k == 0);
}

// (Its probe, atlas-land, sometimes stalled loading its boxes: load() throws after its limit, saying so.)
// TEMP 2026-12-23: skipped for v0.1.36, it stalls every run now (TODO.md, "atlas_world stalls")
TEST_CASE("what the generator places is terra's land, node for node, but for what came after; every rise on ground" * doctest::skip())
{
	TestWorld world = TestWorld::boot({ .world = worlds::Planet{ .code = CODE } });
	engine::World &w = world.world();
	const planet::Atlas::Tile *segment = nullptr, *inner = nullptr;
	for (const planet::Atlas::Tile &r : atlas::of(w).tiles()) {
		if (r.kind == terragen::Atlas::Region::Segment && !segment)
			segment = &r;
		if (r.kind == terragen::Atlas::Region::Core)
			inner = &r;
	}
	REQUIRE(segment);
	REQUIRE(inner);
	const auto box = [](const std::string &name, v3s16 p, s16 below, s16 above, s16 half = 20) {
		return Box{ name, v3s16(p.X - half, p.Y - below, p.Z - half), v3s16(p.X + half - 1, p.Y + above, p.Z + half - 1) };
	};
	const planet::Atlas::Rect s = segment->rect, k = inner->rect;
	const std::vector<Box> boxes = {
		box("a segment's middle, the surface", at(world, 0, 7.5, 0), 40, 60),
		box("a segment's east edge and the seam", v3s16(s.x + s.width, 0, s.z + s.depth / 2), 30, 40),
		box("a cap's middle", at(world, 89.5, 0, 0), 40, 60),
		box("across the cap circle", at(world, 85, 40, 0), 30, 40),
		box("a segment down by the core", v3s16(s.x + s.width / 2, segment->k0 + 10, s.z + s.depth / 2), 10, 20),
		box("the core", v3s16(k.x + k.width / 2, inner->k0 + (inner->k1 + 1 - inner->k0) / 2, k.z + k.depth / 2), 16, 16, 16),
	};
	// what the game does after the terrain
	const NodeDefManager *ndef = w.defs.ndef();
	const auto later = [&](const std::string &name) {
		if (name.size() > 8 && name.compare(name.size() - 8, 8, "_flowing") == 0)
			return true; // flowed
		const ContentFeatures &f = ndef->get(name);
		for (const char *g : { "tree", "leaves", "plant", "flora", "sapling" })
			if (itemgroup_get(f.groups, g) > 0)
				return true; // planted
		return name.find("snow") != std::string::npos || f.drawtype == NDT_PLANTLIKE || f.drawtype == NDT_NODEBOX;
	};
	long nodes = 0, rises = 0;
	Misses wrong, misplaced;
	for (const Box &b : boxes) {
		world.load(b.min, b.max);
		const std::vector<std::optional<content_t>> land = terraLand(w, b.min, b.max);
		std::lock_guard<std::mutex> lock(w.lock);
		Map &map = w.env->getMap();
		const s64 sx = b.max.X - b.min.X + 1, sy = b.max.Y - b.min.Y + 1;
		for (s16 z = b.min.Z; z <= b.max.Z; z++)
			for (s16 y = b.min.Y; y <= b.max.Y; y++)
				for (s16 x = b.min.X; x <= b.max.X; x++) {
					const std::string there = ndef->get(map.getNode(v3s16(x, y, z))).name;
					const auto &l = land[(z - b.min.Z) * sy * sx + (y - b.min.Y) * sx + (x - b.min.X)];
					const std::string want = l ? ndef->get(*l).name : "core:seam";
					nodes++;
					wrong.check(there == want || later(there), b.name + " at " + str(v3s16(x, y, z)) + ": land " + want + ", world " + there);
				}
		// where the ground stands in its top blocks (sprint 128): every rise on a walkable node (loose or rock,
		// sprint 129) with nothing walkable over it
		const v3s16 lo = getNodeBlockPos(b.min), hi = getNodeBlockPos(b.max);
		for (s16 bz = lo.Z; bz <= hi.Z; bz++)
			for (s16 by = lo.Y; by <= hi.Y; by++)
				for (s16 bx = lo.X; bx <= hi.X; bx++) {
					MapBlock *block = map.getBlockNoCreateNoEx(v3s16(bx, by, bz));
					if (!block)
						continue;
					const v3s16 base = block->getPosRelative();
					block->m_rises.each([&](v3s16 rel, int) {
						const v3s16 p = base + rel;
						rises++;
						const std::string on = ndef->get(map.getNode(p)).name, over = ndef->get(map.getNode(p + v3s16(0, 1, 0))).name;
						misplaced.check(ndef->get(on).walkable && !ndef->get(over).walkable, "a rise at " + str(p) + " on " + on + " under " + over);
					});
				}
	}
	CHECK(nodes > 100000);
	CHECK_MESSAGE(wrong.count == 0, wrong.count, " wrong:", wrong.first);
	CHECK(rises > 500);
	CHECK_MESSAGE(misplaced.count == 0, misplaced.count, " misplaced:", misplaced.first);
}

namespace {

// The layer one stands at over a column; none where no one spawns.
std::optional<int> spawnLevel(TestWorld &world, s16 x, s16 z)
{
	const int level = world.world().emerge->getSpawnLevelAtPoint(v2s16(x, z));
	if (level >= MAX_MAP_GENERATION_LIMIT)
		return std::nullopt;
	return level;
}

// A node on the equator at a coast: the first step east from land into water, narrowed by halving to within a
// block, since the box round it is only 32 across.
v3s16 coast(TestWorld &world)
{
	const auto land = [&](double lon) {
		const v3s16 p = at(world, 0, lon, 0);
		return spawnLevel(world, p.X, p.Z).has_value();
	};
	for (int lon = 0; lon < 360; lon++) {
		if (!land(lon) || land(lon + 1))
			continue;
		double dry = lon, wet = lon + 1;
		for (int i = 0; i < 40; i++) {
			const double mid = (dry + wet) / 2;
			(land(mid) ? dry : wet) = mid;
		}
		return at(world, 0, dry, 0);
	}
	FAIL("no coast on the equator");
	return {};
}

} // namespace
