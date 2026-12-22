// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The far view against the world (was tests/checks/far.sh and its probe), on the engine's world alone: areas of a
// terra world made, and column by column, what the far view draws (terraSurface) is what the generator made: the
// ground's block and height and the water over it, in the middle of regions of an atlas planet. (Trees are planted
// per map chunk, which a place's column isn't: the surface has none on a planet.) And the trees: the far view's
// finest tile stands the trunks the generator stood, and from afar, averaged, as many trees and as much crown.
// Six worlds: the default, another body, one facing its star, a double planet's other half, two suns, a close pair.
#include "tests/game/check.h"
#include "tests/game/atlas.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/itemgroup.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include <algorithm>
#include <cmath>

using game_test::TestWorld;
namespace atlas = game_test::atlas;
namespace worlds = game_test::worlds;

namespace {

constexpr double DEG = M_PI / 180;
constexpr s16 SIZE = 96;

void farView(const std::string &code, const std::string &body);

} // namespace

TEST_CASE("the far view is the world: the default planet")
{
	farView("TF30.dGVycmE", "");
}

TEST_CASE("the far view is the world: the Moon, on a world large enough to stand on it")
{
	farView("TF30.dGVycmE.AgKAqoCAAG1mgICAgICAgICCVQ", "moon");
}

TEST_CASE("the far view is the world: one facing its star, its Moon held to it")
{
	farView("TF30.dGVycmE.AQKAqoCAAG1mgICAgICAgICCVQ.AgVlYXJ0aAVFYXJ0aICAgP8TAAAAACIrBFmZgAAABG1vb24ETW9vboCAgAAIkTdQxAJYBFkNgAAA", "");
}

TEST_CASE("the far view is the world: a double planet, on its other half")
{
	farView("TF30.dGVycmE.AQKAqoCABG1mgICAgICAgICCVQ", "b7");
}

TEST_CASE("the far view is the world: two suns, the seed's")
{
	farView("TF30.dGVycmE.AQKAqoCAA21mgICAgICAgICCVQ", "");
}

TEST_CASE("the far view is the world: a close pair the code chooses, Earth under both")
{
	farView("TF30.dGVycmE.AQKAqoCAAG1mgICAgICAgICCVQEBgGk", "");
}

namespace {

// What a block is to the far view: air, a tree, a plant, liquid or solid.
enum class Kind { Air, Tree, Plant, Liquid, Solid };
Kind kind(const NodeDefManager &ndef, const std::string &name)
{
	if (name == "air" || name == "core:seam" || name == "ignore") // (seam: above the tile's top)
		return Kind::Air;
	const ContentFeatures &f = ndef.get(name);
	if (itemgroup_get(f.groups, "tree") > 0 || itemgroup_get(f.groups, "leaves") > 0)
		return Kind::Tree;
	// planted after: tufts, cacti, flora's stems and flowers
	if (itemgroup_get(f.groups, "plant") > 0 || f.drawtype == NDT_PLANTLIKE || f.drawtype == NDT_NODEBOX)
		return Kind::Plant;
	// (the world's water is the matter's since sprint 80: group liquid, not the engine's liquidtype)
	if (f.liquid_type != LIQUID_NONE || itemgroup_get(f.groups, "liquid") > 0 || name == "core:ice")
		return Kind::Liquid; // a frozen sea's top is its water
	return Kind::Solid;
}

void farView(const std::string &code, const std::string &bodyId)
{
	TestWorld world = TestWorld::boot({ .world = worlds::Planet{ .code = code } });
	engine::World &w = world.world();
	const NodeDefManager &ndef = *w.defs.ndef();
	const int b = bodyId.empty() ? planet::Atlas::HOME : atlas::body(w, bodyId);
	const auto node = [&](double lat, double lon) { return atlas::node(w, lat * DEG, lon * DEG, 0, b); };

	// facing its star: a new player starts where it's livable, under a sun that stays
	if (terraFacingStar(w, planet::Atlas::HOME)) {
		const v3s16 at = world.spawn();
		const TerraSun sun = *terraSun(w, intToFloat(at, 1));
		const TerraClimate climate = terraClimate(w, intToFloat(at, 1));
		CHECK(sun.turns == 0);
		CHECK(sun.elevation > -30);
		CHECK(sun.elevation < 45);
		CHECK(climate.temperature > -15);
		CHECK(climate.temperature < 45);
	}

	// by the middle of six regions, found by place: five segments' middles on the equator, and the north pole; each a
	// degree north-east of the middle, within one tile. And woods, for the trees: the four places of a coarse sweep
	// where plants grow thickest (30 places: each pages a tile in, and a paged world's window holds a couple of hundred)
	std::vector<v3s16> areas;
	for (double lon : { 7.5, 82.5, 157.5, 232.5, 307.5 })
		areas.push_back(*node(1, lon + 1));
	areas.push_back(*node(89.5, 45));
	std::vector<std::pair<double, v3s16>> woods;
	for (int lat = -40; lat <= 40; lat += 20)
		for (int lon = 5; lon < 360; lon += 60)
			if (const std::optional<v3s16> at = node(lat, lon); at && atlas::place(w, *at))
				woods.push_back({ terraCover(w, *at), *at });
	std::sort(woods.begin(), woods.end(), [](const auto &x, const auto &y) { return x.first > y.first; });
	for (size_t k = 0; k < woods.size() && k < 4; k++)
		areas.push_back(woods[k].second);

	long columns = 0, ground_ok = 0, water_ok = 0, trunks = 0, far_trunks = 0, both = 0, crowns = 0;
	double expected = 0, stamped = 0, averaged = 0;
	std::string misses;
	int shown = 0;
	const auto miss = [&](const std::string &what) {
		if (shown++ < 12)
			misses += "\n  " + what;
	};
	for (const v3s16 &a : areas) {
		// (another body's land isn't near the home's sea level: round its own ground there)
		const s16 middle = bodyId.empty() ? 0 : terraSurface(w, v3s16(a.X, 0, a.Z)).ground;
		const v3s16 minp(a.X, bodyId.empty() ? -200 : middle - 200, a.Z);
		const v3s16 maxp(a.X + SIZE - 1, bodyId.empty() ? 255 : middle + 200, a.Z + SIZE - 1);
		world.load(minp, maxp);
		// the edges' trees lean in from chunks outside the area: a margin skipped
		for (s16 z = minp.Z + 12; z <= maxp.Z - 12; z++)
			for (s16 x = minp.X + 12; x <= maxp.X - 12; x++) {
				if (!atlas::place(w, v3s16(x, 0, z)))
					continue; // a column that's no place on the planet (seam) has no land to compare
				const TerraSurface s = terraSurface(w, v3s16(x, 0, z));
				// the real column, top down
				std::optional<std::pair<int, std::string>> ground, water;
				for (s16 y = maxp.Y; y >= minp.Y && !ground; y--) {
					const std::string name = world.node(v3s16(x, y, z));
					const Kind k = kind(ndef, name);
					if (k == Kind::Liquid && !water)
						water = std::pair{ (int)y, name };
					if (k == Kind::Solid)
						ground = std::pair{ (int)y, name };
				}
				// the trees: a trunk where the generator stood one, and where the far view's finest tile does (its
				// hand-over to the near world: the same trees, or the boundary shows a forest that isn't). Its base:
				// the first node over the ground that isn't water, a trunk over a shallow standing above it
				s16 base = s.ground + 1;
				while (base < s.ground + 4 && kind(ndef, world.node(v3s16(x, base, z))) == Kind::Liquid)
					base++;
				const auto planted = [&](v3s16 p) { // (a plant's own blocks, its wood or a cactus's flesh)
					const std::string n = world.node(p);
					return kind(ndef, n) == Kind::Tree || n.rfind("core:plant_", 0) == 0;
				};
				const bool trunk = planted(v3s16(x, s.ground, z)) || planted(v3s16(x, base, z));
				const bool far_trunk = terraFarTrunk(w, v3s16(x, 0, z));
				{
					// a crown's sprig at its foot: a tree the generator stood, wood in the map or not
					const v3s16 foot(x, s.ground + 1, z), bp = getNodeBlockPos(foot);
					std::lock_guard<std::mutex> lock(w.lock);
					if (MapBlock *block = w.env->getMap().getBlockNoCreateNoEx(bp))
						if (const sprig::Sprig *sp = block->m_sprigs.get(foot - bp * MAP_BLOCKSIZE))
							crowns += sp->crown();
				}
				expected += terraFarTrees(w, v3s16(x, 0, z));
				const TerraFarCanopy fc = terraFarCanopy(w, v3s16(x, 0, z));
				stamped += fc.stamped;
				averaged += fc.averaged;
				trunks += trunk;
				far_trunks += far_trunk;
				both += trunk && far_trunk;
				if (trunk != far_trunk)
					miss("trunk at " + std::to_string(x) + " " + std::to_string(z) + ": far " + (far_trunk ? "a trunk" : "none"));
				// a tree's trunk stands in its column's top block: that column can't be told
				if (kind(ndef, world.node(v3s16(x, s.ground, z))) == Kind::Tree)
					continue;
				columns++;
				if (ground && ground->first == s.ground && ground->second == s.top)
					ground_ok++;
				else
					miss("ground at " + std::to_string(x) + " " + std::to_string(z) + ": far " + std::to_string(s.ground) + " " + s.top + ", world " +
							(ground ? std::to_string(ground->first) + " " + ground->second : "none"));
				const std::string sw = s.water ? std::to_string(*s.water) + " " + s.liquid : "none";
				const std::string rw = water ? std::to_string(water->first) + " " + water->second : "none";
				// water that has flowed since it was generated is the world's doing
				const bool flowed = water && water->second.size() > 8 && water->second.compare(water->second.size() - 8, 8, "_flowing") == 0;
				if (flowed || sw == rw)
					water_ok++;
				else
					miss("water at " + std::to_string(x) + " " + std::to_string(z) + ": far " + sw + ", world " + rw);
			}
	}
	CAPTURE(misses);
	REQUIRE(columns > 0);
	CHECK((double)ground_ok / columns >= 0.9999);
	CHECK((double)water_ok / columns >= 0.9999);
	// the trees: the far view's finest tile stands the generator's trunks (its voxels are the near world's trees: its
	// trunks the generator's own cut, terra::woodNodes)
	CAPTURE(trunks);
	CAPTURE(far_trunks);
	CAPTURE(both);
	if (trunks == 0 && far_trunks == 0)
		return; // a barren body: nothing to hold the far view to
	CHECK(trunks >= 50); // enough to hold it to
	CHECK((double)both / std::max(trunks, 1L) >= 0.98);
	CHECK((double)both / std::max(far_trunks, 1L) >= 0.98);
	// and from afar, where it's averaged: as many trees as the generator stands, crowns over as much of the ground as
	// the trees stamped there cover (crowns against crowns: the plants under them are the stamped tiles' own)
	CAPTURE(crowns);
	CAPTURE(expected);
	CHECK(std::fabs(expected - crowns) <= std::max(10.0, 0.15 * crowns));
	CAPTURE(stamped);
	CAPTURE(averaged);
	CHECK(std::fabs(averaged - stamped) <= std::max(200.0, 0.2 * stamped));
}

} // namespace
