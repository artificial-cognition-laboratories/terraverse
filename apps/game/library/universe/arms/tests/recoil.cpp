// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/arms/src/ballistics.h"
#include "library/universe/arms/src/bloom.h"
#include "library/vendors/doctest/doctest.h"

using namespace arms;

namespace {
Gun gun(float grams, float speed, float mass, u16 pellets = 1)
{
	Gun g;
	g.shot = { .speed = speed, .mass = grams / 1000, .diameter = 0.008f };
	g.mass = mass;
	g.pellets = pellets;
	return g;
}
const Gun PISTOL = gun(14.9f, 253, 1.1f), RIFLE = gun(12.8f, 760, 3.9f), CARBINE = gun(4, 910, 3.1f), MACHINE = gun(12.8f, 740, 11.6f);
}

TEST_CASE("recoil is the round's momentum over the gun's weight: the same round kicks a machine gun a third as hard")
{
	CHECK(recoil(PISTOL) == doctest::Approx(3.9f).epsilon(0.05));
	CHECK(recoil(RIFLE) == doctest::Approx(3.5f).epsilon(0.05));
	CHECK(recoil(CARBINE) < recoil(RIFLE) / 1.8f);
	CHECK(recoil(MACHINE) < recoil(RIFLE) / 2.5f);
	Gun rocket = gun(2600, 115, 7);
	rocket.recoilless = true;
	CHECK(recoil(rocket) == 0);
}

TEST_CASE("a rifle's shot does several times a pistol's harm")
{
	CHECK(ballistics::harm(RIFLE.shot, 760) > 6 * ballistics::harm(PISTOL.shot, 253));
}

TEST_CASE("shots stray least down the sights, standing still, not having just fired")
{
	const bloom::Motion still{ .sighted = true }, hip{}, walking{ .along = 4, .sighted = true };
	CHECK(bloom::cone(RIFLE, still, 0) == RIFLE.spread);
	CHECK(bloom::cone(RIFLE, hip, 0) > 1);
	CHECK(bloom::cone(RIFLE, walking, 0) > 1);
	const float hot = bloom::fired(RIFLE, 0);
	CHECK(bloom::cone(RIFLE, still, hot) > 0.8f);
	CHECK(bloom::cooled(hot, 1) < 0.02f);
	CHECK(bloom::fired(CARBINE, 0) < hot);
}
