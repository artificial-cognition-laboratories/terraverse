// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/benchmarks/perf.h"

#include "library/universe/physics/physics.h"
#include <cmath>
#include <vector>

using namespace physics;

/*
	What a step of Jolt costs the world (src/engine/runtime/sim, sprint 142's cars): a driven car circling on
	flat ground (suspension, tyres, an engine, the steady state), a handful of cars at once, and a pile of
	stone blocks falling and settling onto the ground (the contact solver's worst moments). Scenes as
	tests/unit/engine/runtime/test_physics.cpp builds them. A result is per step (1/60 s).
*/

namespace {

constexpr float G = 9.81f, WOOD = 600, STONE = 2700;

// A flat floor everywhere: the nodes at y = -1, its top at y = -0.5, in sixteenth slices as shaped ground's are
bool flatGround(v3s16 block, std::vector<aabb3f> &boxes)
{
	if (block.Y != -1)
		return true;
	for (s16 x = 0; x < BLOCK; x++)
		for (s16 z = 0; z < BLOCK; z++)
			for (int s = 0; s < 16; s++)
				boxes.push_back(aabb3f(x - 0.5f, BLOCK - 1.5f, z - 0.5f + s / 16.f, x + 0.5f, BLOCK - 0.5f, z - 0.5f + (s + 1) / 16.f));
	return true;
}

World::Opts flat()
{
	return World::Opts{ physics::uniform(v3f(0, -G, 0)), physics::boxed(flatGround) };
}

Body block(v3f centre, v3f size, float density)
{
	return Body{ { Box{ aabb3f(centre - size * 0.5f, centre + size * 0.5f), density, 0.6f } }, std::nullopt };
}

// A wooden plate 2 long and 1 wide on four wheels, its back ones driven by an engine, its front ones steered
Assembly car(float power)
{
	Assembly a;
	a.bodies.push_back(block(v3f(0), v3f(2, 0.25f, 1), WOOD));
	for (float x : { -0.7f, 0.7f })
		for (float z : { -0.65f, 0.65f }) {
			const v3f c(x, -0.1f, z);
			Body w = block(c, v3f(0.6f, 0.6f, 0.2f), WOOD);
			w.round = Round{ c, v3f(0, 0, 1), 0.4f, 0.1f };
			Wheel wheel{ a.bodies.size(), c, v3f(0, 0, 1), 0.4f, 0.1f, 0.02f * 470 / 4 * G * 0.4f };
			wheel.steers = x > 0;
			wheel.driven = x < 0;
			a.wheels.push_back(wheel);
			a.bodies.push_back(w);
		}
	a.power = power;
	a.rpm = 6000;
	a.facing = v3f(1, 0, 0);
	return a;
}

void run(World &w, int steps)
{
	for (int i = 0; i < steps; i++)
		w.step(STEP);
}

// A car stood on the floor with the engine running full lock: it circles, on and on
World::Id circling(World &w, v3d at)
{
	const World::Id id = w.add(car(3000), Pose{ at, {} });
	run(w, 60);
	w.drive(id, Drive{ 1, 1, 0 });
	run(w, 120);
	return id;
}

} // namespace

BENCH("physics: cars driven on flat ground")
{
	World one(flat());
	const World::Id car1 = circling(one, v3d(2, 0.1, 8));
	one.players({ Capsule{ v3d(2, -0.5, 8), 0.3f, 1.8f } }); // someone near: it stays Live
	const v3d from = one.pose(car1).position;
	perf::measure("physics.step.car", [&] { run(one, 60); }, { .batch = 60, .unit = "step", .epochs = 5 });
	CHECK(one.pose(car1).position.getDistanceFrom(from) > 0.1); // it moved
	CHECK(one.pose(car1).position.Y > -0.5);                    // and stayed on the floor

	World many(flat());
	std::vector<World::Id> cars;
	for (int i = 0; i < 6; i++)
		cars.push_back(circling(many, v3d(2 + 6 * i, 0.1, 8)));
	many.players({ Capsule{ v3d(14, -0.5, 8), 0.3f, 1.8f } });
	const v3d first = many.pose(cars[0]).position;
	perf::measure("physics.step.cars6", [&] { run(many, 60); }, { .batch = 60, .unit = "step", .epochs = 5 });
	CHECK(many.pose(cars[0]).position.getDistanceFrom(first) > 0.1);
}

BENCH("physics: a pile of blocks falling onto the ground")
{
	// 4 × 4 × 3 stone blocks dropped in a stack a little askew, 1.5 s of it (the world made each run, with the ground read)
	Assembly a;
	a.bodies.push_back(block(v3f(0), v3f(0.9f), STONE));
	double lowest = 0;
	perf::measure("physics.step.pile", [&] {
		World w(flat());
		w.players({ Capsule{ v3d(3, -0.5, 3), 0.3f, 1.8f } });
		std::vector<World::Id> ids;
		for (int y = 0; y < 3; y++)
			for (int x = 0; x < 4; x++)
				for (int z = 0; z < 4; z++)
					ids.push_back(w.add(a, Pose{ v3d(x * 0.95 + 0.07 * y, 1.5 + y * 1.1, z * 0.95 + 0.05 * x), {} }));
		run(w, 90);
		lowest = w.pose(ids.back()).position.Y;
		perf::keep(lowest);
	}, { .batch = 90, .unit = "step", .epochs = 5 });
	CHECK(lowest < 3.7); // it fell (it was dropped from 3.7)
}
