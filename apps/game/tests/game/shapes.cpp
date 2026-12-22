// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The land a test can stand its world on (tests/game/land.h): flat ground, or a planet from its code.
#include "tests/game/check.h"

#include "src/engine/engine.h"
#include "src/engine/runtime/state/world/spawn.h"

using game_test::TestWorld;
namespace worlds = game_test::worlds;

TEST_CASE("a flat world is its ground at and under its top, and air over it")
{
	TestWorld world = TestWorld::boot({ .world = worlds::Flat{ .ground = "core:dirt", .top = 2 } });
	world.load({ -4, -2, -4 }, { 4, 6, 4 });
	CHECK(world.node({ 0, -2, 0 }) == "core:dirt");
	CHECK(world.node({ 3, 2, -3 }) == "core:dirt");
	CHECK(world.node({ 0, 3, 0 }) == "air");
}

TEST_CASE("a planet's world is its land: ground a few nodes under where players start, air over it")
{
	TestWorld world = TestWorld::boot({ .world = worlds::Planet{ .code = "TF30.dGVycmE" } });
	const v3s16 spawn = floatToInt(findSpawn(world.world()), BS);
	world.load(spawn - v3s16(0, 8, 0), spawn + v3s16(0, 4, 0));
	int ground = 0; // how far under the spawn the land is
	while (ground < 8 && world.node(spawn - v3s16(0, ground, 0)) == "air")
		ground++;
	CHECK(ground > 0);
	CHECK(ground < 8);
	CHECK(world.node(spawn + v3s16(0, 3, 0)) == "air");
}
