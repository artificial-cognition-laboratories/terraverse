// Terraverse: a driver's feet and hands, and the gearbox (library/universe/physics/src/vehicles/driver.h, powertrain.h)
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"

#include "library/universe/physics/physics.h"
#include <cmath>

using namespace physics;

namespace {

constexpr float DT = 1 / 60.f;

Driver::Controls held(Driver &d, Drive keys, float pace, float seconds);

} // namespace

TEST_CASE("Driving: the pedals ease down and up")
{
	Driver d({ 2 });
	const float half = held(d, Drive{ 1, 0, 0 }, 0, 0.2f).throttle;
	CHECK_MESSAGE((half > 0.4f && half < 0.6f), "half way down at ", half);
	CHECK(held(d, Drive{ 1, 0, 0 }, 5, 0.3f).throttle == 1);
	CHECK(held(d, Drive{ 0, 0, 0 }, 5, 0.15f).throttle == 0);
}

TEST_CASE("Driving: back brakes while going forward, then reverses")
{
	Driver d({ 2 });
	const Driver::Controls fast = held(d, Drive{ -1, 0, 0 }, 10, 0.5f);
	CHECK((fast.brake == 1 && fast.throttle == 0));
	const Driver::Controls slow = held(d, Drive{ -1, 0, 0 }, 0.1f, 0.6f);
	CHECK((slow.brake == 0 && slow.throttle == -1));
}

TEST_CASE("Driving: it steers less the faster it goes")
{
	Driver d({ 2 });
	const float parked = held(d, Drive{ 0, 1, 0 }, 0, 1).steer, town = held(d, Drive{ 0, 1, 0 }, 10, 1).steer,
			flat_out = held(d, Drive{ 0, 1, 0 }, 35, 1).steer;
	CHECK_MESSAGE((parked > 0.59f && town < 0.3f && flat_out < 0.1f && flat_out > 0.05f), parked, ", ", town, ", ", flat_out);
	CHECK(std::fabs(held(d, Drive{ 0, 0, 0 }, 10, 0.5f).steer) < 1e-4f);
}

TEST_CASE("Driving: held at a standstill")
{
	Driver d({ 2 });
	CHECK(held(d, Drive{ 0, 0, 0 }, 0.1f, 0.5f).brake > 0.3f);
	CHECK(held(d, Drive{ 0, 0, 0 }, 5, 0.5f).brake == 0); // rolling on, it's let
}

TEST_CASE("Driving: the gears")
{
	Powertrain p({ 40000, { 10, 20 } });
	const float first = p.step(1, 2, DT);
	CHECK((first > 4000 && p.step(0.5f, 2, DT) < first * 0.51f));
	CHECK(p.step(1, 9.5f, DT) == 0); // changing up
	for (int i = 0; i < 12; i++)
		p.step(1, 9.5f, DT);
	const float second = p.step(1, 9.5f, DT);
	CHECK_MESSAGE((second > 0 && second < first * 0.6f), "in second it pushes ", second);
	CHECK(p.step(1, 20.5f, DT) == 0); // past its most revs
	CHECK(p.step(-1, 0, DT) < 0);
}

TEST_CASE("Driving: let go, it holds back")
{
	Powertrain p({ 40000, { 10 } });
	CHECK((p.step(0, 8, DT) < 0 && p.step(0, -8, DT) > 0 && p.step(0, 0, DT) == 0));
}

TEST_CASE("Driving: never pushes against the wheels")
{
	Powertrain p({ 40000, { 10 } });
	CHECK((p.step(-1, 6, DT) == 0 && p.step(1, -6, DT) == 0)); // rolling the other way: the brakes'
	CHECK(p.step(-1, 0.2f, DT) < 0);                           // at a crawl, it's driven back
}

namespace {

// `keys` held for so long, going at `pace`.
Driver::Controls held(Driver &d, Drive keys, float pace, float seconds)
{
	Driver::Controls now;
	for (int i = 0; i < std::lround(seconds / DT); i++)
		now = d.step(keys, pace, DT);
	return now;
}

} // namespace
