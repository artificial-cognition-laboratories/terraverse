// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2013 celeron55, Perttu Ahola <celeron55@gmail.com>

#include "tests/unit/unit.h"
#include "src/engine/runtime/state/map/dummymap.h"
#include "src/engine/runtime/state/environment/environment.h"
#include "src/engine/platform/base/printing.h"

#include "src/engine/runtime/state/objects/collision.h"

namespace {
	v3f fpos(f32 x, f32 y, f32 z);
	void near(f32 actual, f32 expected);
	void near(const v3f &actual, const v3f &expected);

	class TestEnvironment : public Environment {
		DummyMap map;
	public:
		TestEnvironment(IGameDef *gamedef)
			: Environment(gamedef, 0), map(gamedef, {-1, -1, -1}, {1, 1, 1})
		{
			map.fill({-1, -1, -1}, {1, 1, 1}, MapNode(CONTENT_AIR));
		}

		void step(f32 dtime) override {}

		Map &getMap() override { return map; }

		void getSelectedActiveObjects(const core::line3d<f32> &shootline_on_map,
			std::vector<PointedThing> &objects,
			const std::optional<Pointabilities> &pointabilities) override {}
	};
}

////////////////////////////////////////////////////////////////////////////////

TEST_CASE("Collision: axis aligned collision finds the side and time")
{
	for (s16 bx = -3; bx <= 3; bx++)
	for (s16 by = -3; by <= 3; by++)
	for (s16 bz = -3; bz <= 3; bz++) {
		// X-
		{
			aabb3f s(bx, by, bz, bx+1, by+1, bz+1);
			aabb3f m(bx-2, by, bz, bx-1, by+1, bz+1);
			v3f v(1, 0, 0);
			f32 dtime = 1.0f;
			CHECK(axisAlignedCollision(s, m, v, &dtime) == 0);
			CHECK(fabs(dtime - 1.000) < 0.001);
		}
		{
			aabb3f s(bx, by, bz, bx+1, by+1, bz+1);
			aabb3f m(bx-2, by, bz, bx-1, by+1, bz+1);
			v3f v(-1, 0, 0);
			f32 dtime = 1.0f;
			CHECK(axisAlignedCollision(s, m, v, &dtime) == -1);
		}
		{
			aabb3f s(bx, by, bz, bx+1, by+1, bz+1);
			aabb3f m(bx-2, by+1.5, bz, bx-1, by+2.5, bz+1);
			v3f v(1, 0, 0);
			f32 dtime = 1.0f;
			CHECK(axisAlignedCollision(s, m, v, &dtime) == -1);
		}
		{
			aabb3f s(bx, by, bz, bx+1, by+1, bz+1);
			aabb3f m(bx-2, by-1.5, bz, bx-1.5, by+0.5, bz+1);
			v3f v(0.5, 0.1, 0);
			f32 dtime = 3.0f;
			CHECK(axisAlignedCollision(s, m, v, &dtime) == 0);
			CHECK(fabs(dtime - 3.000) < 0.001);
		}
		{
			aabb3f s(bx, by, bz, bx+1, by+1, bz+1);
			aabb3f m(bx-2, by-1.5, bz, bx-1.5, by+0.5, bz+1);
			v3f v(0.5, 0.1, 0);
			f32 dtime = 3.0f;
			CHECK(axisAlignedCollision(s, m, v, &dtime) == 0);
			CHECK(fabs(dtime - 3.000) < 0.001);
		}

		// X+
		{
			aabb3f s(bx, by, bz, bx+1, by+1, bz+1);
			aabb3f m(bx+2, by, bz, bx+3, by+1, bz+1);
			v3f v(-1, 0, 0);
			f32 dtime = 1.0f;
			CHECK(axisAlignedCollision(s, m, v, &dtime) == 0);
			CHECK(fabs(dtime - 1.000) < 0.001);
		}
		{
			aabb3f s(bx, by, bz, bx+1, by+1, bz+1);
			aabb3f m(bx+2, by, bz, bx+3, by+1, bz+1);
			v3f v(1, 0, 0);
			f32 dtime = 1.0f;
			CHECK(axisAlignedCollision(s, m, v, &dtime) == -1);
		}
		{
			aabb3f s(bx, by, bz, bx+1, by+1, bz+1);
			aabb3f m(bx+2, by, bz+1.5, bx+3, by+1, bz+3.5);
			v3f v(-1, 0, 0);
			f32 dtime = 1.0f;
			CHECK(axisAlignedCollision(s, m, v, &dtime) == -1);
		}
		{
			aabb3f s(bx, by, bz, bx+1, by+1, bz+1);
			aabb3f m(bx+2, by-1.5, bz, bx+2.5, by-0.5, bz+1);
			v3f v(-0.5, 0.2, 0); // 0.200000003 precisely
			f32 dtime = 2.51f;
			CHECK(axisAlignedCollision(s, m, v, &dtime) == 1);  // Y, not X!
			CHECK(fabs(dtime - 2.500) < 0.001);
		}
		{
			aabb3f s(bx, by, bz, bx+1, by+1, bz+1);
			aabb3f m(bx+2, by-1.5, bz, bx+2.5, by-0.5, bz+1);
			v3f v(-0.5, 0.3, 0); // 0.300000012 precisely
			f32 dtime = 2.1f;
			CHECK(axisAlignedCollision(s, m, v, &dtime) == 0);
			CHECK(fabs(dtime - 2.000) < 0.001);
		}

		// TODO: Y-, Y+, Z-, Z+

		// misc
		{
			aabb3f s(bx, by, bz, bx+2, by+2, bz+2);
			aabb3f m(bx+2.3, by+2.29, bz+2.29, bx+4.2, by+4.2, bz+4.2);
			v3f v(-1./3, -1./3, -1./3);
			f32 dtime = 1.0f;
			CHECK(axisAlignedCollision(s, m, v, &dtime) == 0);
			CHECK(fabs(dtime - 0.9) < 0.001);
		}
		{
			aabb3f s(bx, by, bz, bx+2, by+2, bz+2);
			aabb3f m(bx+2.29, by+2.3, bz+2.29, bx+4.2, by+4.2, bz+4.2);
			v3f v(-1./3, -1./3, -1./3);
			f32 dtime = 1.0f;
			CHECK(axisAlignedCollision(s, m, v, &dtime) == 1);
			CHECK(fabs(dtime - 0.9) < 0.001);
		}
		{
			aabb3f s(bx, by, bz, bx+2, by+2, bz+2);
			aabb3f m(bx+2.29, by+2.29, bz+2.3, bx+4.2, by+4.2, bz+4.2);
			v3f v(-1./3, -1./3, -1./3);
			f32 dtime = 1.0f;
			CHECK(axisAlignedCollision(s, m, v, &dtime) == 2);
			CHECK(fabs(dtime - 0.9) < 0.001);
		}
		{
			aabb3f s(bx, by, bz, bx+2, by+2, bz+2);
			aabb3f m(bx-4.2, by-4.2, bz-4.2, bx-2.3, by-2.29, bz-2.29);
			v3f v(1./7, 1./7, 1./7);
			f32 dtime = 17.1f;
			CHECK(axisAlignedCollision(s, m, v, &dtime) == 0);
			CHECK(fabs(dtime - 16.1) < 0.001);
		}
		{
			aabb3f s(bx, by, bz, bx+2, by+2, bz+2);
			aabb3f m(bx-4.2, by-4.2, bz-4.2, bx-2.29, by-2.3, bz-2.29);
			v3f v(1./7, 1./7, 1./7);
			f32 dtime = 17.0f;
			CHECK(axisAlignedCollision(s, m, v, &dtime) == 1);
			CHECK(fabs(dtime - 16.1) < 0.001);
		}
		{
			aabb3f s(bx, by, bz, bx+2, by+2, bz+2);
			aabb3f m(bx-4.2, by-4.2, bz-4.2, bx-2.29, by-2.29, bz-2.3);
			v3f v(1./7, 1./7, 1./7);
			f32 dtime = 17.0f;
			CHECK(axisAlignedCollision(s, m, v, &dtime) == 2);
			CHECK(fabs(dtime - 16.1) < 0.001);
		}
	}
}

TEST_CASE("Collision: a body moving over ground")
{
	unit::Defs defs;
	IGameDef *const gamedef = &defs;
	auto env = std::make_unique<TestEnvironment>(gamedef);
	g_collision_problems_encountered = false;

	for (s16 x = 0; x < MAP_BLOCKSIZE; x++)
	for (s16 z = 0; z < MAP_BLOCKSIZE; z++)
		env->getMap().setNode({x, 0, z}, MapNode(defs.content.stone));

	v3f pos, speed, accel;
	const aabb3f box(fpos(-0.1f, 0, -0.1f), fpos(0.1f, 1.4f, 0.1f));
	CollisionMoveResult res;

	const auto collide = [&](f32 dtime) {
			return collisionMoveSimple(env.get(), gamedef, box, 0.0f, dtime,
				&pos, &speed, accel, NULL, true, StepUpMode::LEGACY);
	};

	/* simple movement with accel */
	pos   = fpos(4, 1, 4);
	speed = fpos(0, 0, 0);
	accel = fpos(0, 1, 0);
	res = collide(1.0f);

	CHECK((!res.touching_ground && !res.collides && !res.standing_on_object));
	CHECK(res.collisions.empty());
	near(pos, fpos(4, 1.5f, 4));
	near(speed, fpos(0, 1, 0));

	/* standing on ground */
	pos   = fpos(0, 0.5f, 0);
	speed = fpos(0, 0, 0);
	accel = fpos(0, -9.81f, 0);
	res = collide(0.05f);

	CHECK(res.collides);
	CHECK(res.touching_ground);
	CHECK(!res.standing_on_object);
	near(pos, fpos(0, 0.5f, 0));
	near(speed, fpos(0, 0, 0));
	CHECK(res.collisions.size() == 1);
	{
		auto &ci = res.collisions.front();
		CHECK(ci.type == COLLISION_NODE);
		CHECK(ci.axis == COLLISION_AXIS_Y);
		CHECK(ci.node_p == v3s16(0, 0, 0));
	}

	/* glitched into ground */
	pos   = fpos(0, 0.499f, 0);
	speed = fpos(0, 0, 0);
	accel = fpos(0, -9.81f, 0);
	res = collide(0.05f);

	near(pos, fpos(0, 0.5f, 0)); // moved back out
	near(speed, fpos(0, 0, 0));
	CHECK(res.collides);
	CHECK(res.touching_ground);
	CHECK(!res.standing_on_object);
	CHECK(res.collisions.size() == 1);
	{
		auto &ci = res.collisions.front();
		CHECK(ci.type == COLLISION_NODE);
		CHECK(ci.axis == COLLISION_AXIS_Y);
		CHECK(ci.node_p == v3s16(0, 0, 0));
	}

	/* falling on ground */
	pos   = fpos(0, 1.2345f, 0);
	speed = fpos(0, -3.f, 0);
	accel = fpos(0, -9.81f, 0);
	res = collide(0.5f);

	CHECK(res.collides);
	CHECK(res.touching_ground);
	CHECK(!res.standing_on_object);
	// Current collision code uses linear collision, which incorrectly yields a collision at 0.741 here
	// but usually this resolves itself in the next dtime, fortunately.
	// Parabolic collision should correctly find this in one step.
	// near(pos, fpos(0, 0.5f, 0));
	near(speed, fpos(0, 0, 0));
	CHECK(res.collisions.size() == 1);
	{
		auto &ci = res.collisions.front();
		CHECK(ci.type == COLLISION_NODE);
		CHECK(ci.axis == COLLISION_AXIS_Y);
		CHECK(ci.node_p == v3s16(0, 0, 0));
	}

	/* jumping on ground */
	pos   = fpos(0, 0.5f, 0);
	speed = fpos(0, 2.0f, 0);
	accel = fpos(0, -9.81f, 0);
	res = collide(0.2f);
	CHECK((!res.collides && !res.touching_ground && !res.standing_on_object));

	res = collide(0.5f);

	CHECK(res.collides);
	CHECK(res.touching_ground);
	CHECK(!res.standing_on_object);
	// Current collision code uses linear collision, which incorrectly yields a collision at 0.672 here
	// but usually this resolves itself in the next dtime, fortunately.
	// Parabolic collision should correctly find this in one step.
	// near(pos, fpos(0, 0.5f, 0));
	near(speed, fpos(0, 0, 0));
	CHECK(res.collisions.size() == 1);
	{
		auto &ci = res.collisions.front();
		CHECK(ci.type == COLLISION_NODE);
		CHECK(ci.axis == COLLISION_AXIS_Y);
		CHECK(ci.node_p == v3s16(0, 0, 0));
	}

	/* moving over ground, no gravity */
	pos   = fpos(0, 0.5f, 0);
	speed = fpos(-1.6f, 0, -1.7f);
	accel = fpos(0, 0.0f, 0);
	res = collide(1.0f);

	CHECK(!res.collides);
	// CHECK(res.touching_ground); // no gravity, so not guaranteed
	CHECK(!res.standing_on_object);
	near(pos, fpos(-1.6f, 0.5f, -1.7f));
	near(speed, fpos(-1.6f, 0, -1.7f));
	CHECK(res.collisions.empty());

	/* moving over ground, with gravity */
	pos   = fpos(5.5f, 0.5f, 5.5f);
	speed = fpos(-1.0f, 0.0f, -0.1f);
	accel = fpos(0, -9.81f, 0);
	res = collide(1.0f);

	CHECK(res.collides);
	CHECK(res.touching_ground);
	CHECK(!res.standing_on_object);
	near(pos, fpos(4.5f, 0.5f, 5.4f));
	near(speed, fpos(-1.0f, 0, -0.1f));
	CHECK(res.collisions.size() == 1);
	{ // first collision on y axis zeros speed and acceleration.
		auto &ci = res.collisions.front();
		CHECK(ci.type == COLLISION_NODE);
		CHECK(ci.axis == COLLISION_AXIS_Y);
		CHECK(ci.node_p == v3s16(5, 0, 5));
	}

	/* not moving never collides */
	pos   = fpos(0, -100, 0);
	speed = fpos(0, 0, 0);
	accel = fpos(0, 0, 0);
	res = collide(1/60.0f);
	CHECK(!res.collides);

	/* collision in ignore */
	pos   = fpos(0, -100, 0);
	speed = fpos(5, 0, 0);
	accel = fpos(0, 0, 0);
	res = collide(1/60.0f);
	near(speed, fpos(0, 0, 0));
	CHECK(!res.collides); // FIXME this is actually inconsistent
	CHECK(res.collisions.empty());

	// TODO things to test:
	// standing_on_object, multiple collisions, bouncy, stepheight

	// No warnings should have been raised during our test.
	CHECK(!g_collision_problems_encountered);
}

namespace {

v3f fpos(f32 x, f32 y, f32 z)
{
	return BS * v3f(x, y, z);
}

void near(f32 actual, f32 expected)
{
	CHECK_MESSAGE(fabsf(actual - expected) <= 0.0001f, "actual: ", actual, " expected: ", expected);
}

void near(const v3f &actual, const v3f &expected)
{
	near(actual.X, expected.X);
	near(actual.Y, expected.Y);
	near(actual.Z, expected.Z);
}

} // namespace
