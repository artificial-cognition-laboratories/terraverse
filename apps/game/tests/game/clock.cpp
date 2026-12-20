// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// A world's clock turned with no server: World::step, everything in it moving.
#include "tests/game/check.h"

#include "src/engine/engine.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"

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

TEST_CASE("a world starts at the hour its settings say")
{
	engine::WorldSettings settings;
	settings.active.start_time = 18000; // dusk, where the game starts at morning
	TestWorld world = TestWorld::boot({ .settings = settings });
	CHECK(world.world().env->getTimeOfDay() == 18000);
}

TEST_CASE("two worlds side by side keep to themselves")
{
	engine::WorldSettings dusk;
	dusk.active.start_time = 18000;
	TestWorld a = TestWorld::boot({});
	TestWorld b = TestWorld::boot({ .settings = dusk });
	const v3s16 at(0, 10, 0);
	a.load(at, at);
	b.load(at, at);
	a.set(at, "core:log");
	a.run(1);
	b.run(1);
	CHECK(a.node(at) == "core:log");
	CHECK(b.node(at) != "core:log");
	CHECK(a.world().env->getTimeOfDay() != b.world().env->getTimeOfDay());
}
