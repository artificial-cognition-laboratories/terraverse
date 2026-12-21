// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"
#include "src/client/world/player/thrust.h"
#include <cmath>
#include <iostream>

/*
	Flying's controls (src/client/world/player/thrust.h): the throttle's notches and sweep, held up slow and
	thrown fast when let go, the brake, and fast enough to leave the ground for orbit.
*/

namespace {

constexpr float DT = 1 / 60.f;
const v3f AHEAD(0, 0, 1), SIDE(1, 0, 0);
const physics::Here VACUUM{ v3f(0, -9.81f, 0), 0 }, SEA{ v3f(0, -9.81f, 0), 1.2f };

// `keys` held for `s` seconds, from `v`.
v3f fly(Thrust &t, v3f v, const Thrust::Keys &keys, float s, const physics::Here &h = VACUUM)
{
	for (float at = 0; at < s; at += DT)
		v = t.step(v, AHEAD, SIDE, keys, h, DT);
	return v;
}

} // namespace

TEST_CASE("Thrust: the throttle steps by notches and sweeps to orbital speeds")
{
	Thrust t;
	t.start();
	CHECK(std::fabs(t.cruise() - 10) < 0.01f);
	Thrust::Keys faster, slower, none;
	faster.faster = true;
	slower.slower = true;
	fly(t, v3f(0), faster, DT); // a tap: one notch
	fly(t, v3f(0), none, DT);
	CHECK(std::fabs(t.cruise() - 20) < 0.01f);
	for (int i = 0; i < 4; i++) { // the slowest's the floor
		fly(t, v3f(0), slower, DT);
		fly(t, v3f(0), none, DT);
	}
	CHECK(std::fabs(t.cruise() - 5) < 0.01f);
	fly(t, v3f(0), faster, 8); // held, it sweeps to the top: orbital speeds
	CHECK(std::fabs(t.cruise() - 10240) < 0.5f);
}

TEST_CASE("Thrust: let go, it is held up slow and thrown fast")
{
	Thrust t;
	t.start();
	// slow: held up, but for a gentle sink
	const v3f sunk = fly(t, v3f(0), {}, 2);
	std::cout << "let go at a standstill, 2 s: " << sunk.Y << " nodes/s" << std::endl;
	CHECK((sunk.Y < -0.5f && sunk.Y > -1.5f));
	// going along, let go: it keeps going (no air here to slow it), only held up
	const v3f drift = fly(t, v3f(8, 0, 0), {}, 2);
	std::cout << "let go going along at 8, 2 s: " << drift.X << " along, " << drift.Y << " up" << std::endl;
	CHECK((std::fabs(drift.X - 8) < 0.01f && drift.Y < 0 && drift.Y > -1.5f));
	// fast: thrown, only the pull acts (round the planet, fast enough)
	const v3f thrown = fly(t, v3f(100, 0, 0), {}, 1);
	CHECK((std::fabs(thrown.X - 100) < 0.01f && std::fabs(thrown.Y + 9.81f) < 0.2f));
}

TEST_CASE("Thrust: it flies at its setting")
{
	Thrust t;
	t.start();
	Thrust::Keys faster, ahead;
	faster.faster = true;
	ahead.ahead = 1;
	fly(t, v3f(0), faster, 1.2f); // up a couple of doublings
	const float cruise = t.cruise();
	const v3f v = fly(t, v3f(0), ahead, 6);
	std::cout << "set to " << cruise << ", flying ahead 6 s: " << v.Z << " ahead, " << v.Y << " up" << std::endl;
	CHECK((std::fabs(v.Z - cruise) < cruise * 0.05f && std::fabs(v.Y) < 1));
}

TEST_CASE("Thrust: the brake stops it")
{
	Thrust t;
	t.start();
	Thrust::Keys brake;
	brake.brake = true;
	const v3f v = fly(t, v3f(0, 0, 100), brake, 4);
	std::cout << "braking from 100 nodes/s, 4 s: " << v.getLength() << std::endl;
	CHECK(v.getLength() < 1);
}

TEST_CASE("Thrust: air holds it back")
{
	Thrust t;
	t.start();
	Thrust::Keys flat_out;
	flat_out.faster = true;
	fly(t, v3f(0), flat_out, 8);
	Thrust::Keys ahead;
	ahead.ahead = 1;
	const v3f sea = fly(t, v3f(0), ahead, 30, SEA), space = fly(t, v3f(0), ahead, 30);
	std::cout << "flat out, 30 s: " << sea.Z << " nodes/s at sea level, " << space.Z << " with no air" << std::endl;
	CHECK((sea.Z < 600 && space.Z > 8000)); // low down the air holds it; high up, km/s are in reach
}
