// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// A world's clock turned with no server: World::step, everything in it moving.
#include "tests/game/check.h"

using game_test::TestWorld;

TEST_CASE("a log in the world stays put as its clock turns")
{
	TestWorld world = TestWorld::boot({});
	const v3s16 at(0, 10, 0);
	world.load(at, at);
	world.set(at, "core:log");
	world.run(2);
	CHECK(world.node(at) == "core:log");
}
