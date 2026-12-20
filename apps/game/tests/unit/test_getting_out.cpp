// Terraverse: where a driver's feet go as they get out (client/world/player/getting_out.h)
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "src/client/world/player/getting_out.h"

namespace {

getting_out::Opts flat();

} // namespace

TEST_CASE("GettingOut: they get out on the side they look to")
{
	getting_out::Opts o = flat();
	const std::optional<v3f> right = getting_out::place(o);
	CHECK((right && right->X > 1.3f && std::fabs(right->Y + 0.5f) < 0.05f));
	o.look = v3f(-1, 0, 0.2f);
	const std::optional<v3f> left = getting_out::place(o);
	CHECK((left && left->X < -1.3f));
}

TEST_CASE("GettingOut: a wall on one side sends them to the other")
{
	getting_out::Opts o = flat();
	o.solid = [](v3s16 p) { return p.Y < 0 || p.X >= 1; };
	const std::optional<v3f> at = getting_out::place(o);
	CHECK((at && at->X < -1.3f));
}

TEST_CASE("GettingOut: they stand on low ground, not in it")
{
	getting_out::Opts o = flat();
	o.filled = [](v3s16 p) { return p.Y == 0 ? 7 / 16.f : 0.f; };
	const std::optional<v3f> at = getting_out::place(o);
	CHECK((at && at->Y >= -0.5f + 7 / 16.f));
}

TEST_CASE("GettingOut: boxed in, there is nowhere to get out")
{
	getting_out::Opts o = flat();
	o.solid = [](v3s16) { return true; };
	CHECK(!getting_out::place(o));
}

TEST_CASE("GettingOut: the wheels count in the vehicle's extent")
{
	physics::Assembly a;
	a.bodies.push_back({ { { aabb3f(v3f(-0.4f), v3f(0.4f)), 1000, 0.6f } }, {} });
	physics::Wheel w{};
	w.centre = v3f(1, 0, 1);
	w.axis = v3f(1, 0, 0);
	w.radius = 0.4f;
	w.half_width = 0.2f;
	a.wheels.push_back(w);
	const aabb3f all = getting_out::extent(a);
	CHECK((std::fabs(all.MaxEdge.X - 1.2f) < 1e-4f && std::fabs(all.MaxEdge.Z - 1.4f) < 1e-4f));
}

namespace {

// Facing +z on flat ground whose top is y = -0.5, a node out either side, looking right.
getting_out::Opts flat()
{
	getting_out::Opts o;
	o.extent = aabb3f(v3f(-1, -0.5f, -2), v3f(1, 1.5f, 2));
	o.seat = v3f(0, 0.2f, 0);
	o.facing = v3f(0, 0, 1);
	o.look = v3f(1, 0, 0.2f);
	o.solid = [](v3s16 p) { return p.Y < 0; };
	o.filled = [](v3s16) { return 0.f; };
	return o;
}

} // namespace
