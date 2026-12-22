// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Timber (engine/runtime/game/timber): a tree of blocks dug at its trunk comes down all at once; a wall of logs
// someone built (no leaves) stands when one's dug.
#include "tests/game/check.h"

#include "src/engine/engine.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/game/timber/timber.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"

using game_test::TestWorld;
namespace worlds = game_test::worlds;

TEST_CASE("a tree of blocks dug at its foot comes down all at once; a wall of logs stands")
{
	TestWorld world = TestWorld::boot({ .world = worlds::Flat{ .ground = "core:dirt", .top = 0 } });
	world.load({ -8, -1, -8 }, { 8, 10, 8 });
	engine::World &w = world.world();
	// a tree: five logs, a crown round its top
	for (s16 y = 1; y <= 5; y++)
		world.set({ 0, y, 0 }, "core:log");
	for (s16 y = 4; y <= 6; y++)
		for (s16 z = -1; z <= 1; z++)
			for (s16 x = -1; x <= 1; x++)
				if (world.node({ x, y, z }) == "air")
					world.set({ x, y, z }, "core:leaves");
	const MapNode foot = w.env->getMap().getNode({ 0, 1, 0 });
	REQUIRE(interact::dig(w, nullptr, { 0, 1, 0 }));
	CHECK(timber::fell(w, { 0, 1, 0 }, foot) == 4);
	for (s16 y = 1; y <= 6; y++)
		CHECK(world.node({ 0, y, 0 }) == "air");
	CHECK(world.node({ 1, 5, 1 }) == "air"); // its leaves with it

	// a wall: logs side by side and stacked, no leaves
	for (s16 y = 1; y <= 3; y++)
		for (s16 x = 4; x <= 6; x++)
			world.set({ x, y, 4 }, "core:log");
	const MapNode brick = w.env->getMap().getNode({ 5, 1, 4 });
	REQUIRE(interact::dig(w, nullptr, { 5, 1, 4 }));
	CHECK(timber::fell(w, { 5, 1, 4 }, brick) == 0);
	CHECK(world.node({ 5, 2, 4 }) == "core:log");
	CHECK(world.node({ 4, 1, 4 }) == "core:log");
}
