// Terraverse: a driver's feet and hands, and the gearbox (library/universe/physics/vehicles/driver.h, powertrain.h)
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"

#include "library/universe/physics/vehicles/driver.h"
#include "library/universe/physics/vehicles/powertrain.h"
#include <cmath>

using namespace physics;

class TestDriving : public TestBase
{
public:
	TestDriving() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestDriving"; }

	void runTests(IGameDef *gamedef);

	void testPedalsEase();
	void testBackBrakesThenReverses();
	void testSteersLessTheFasterItGoes();
	void testHeldAtAStandstill();
	void testGears();
	void testHoldsBackLetGo();
	void testNeverAgainstTheWheels();
};

static TestDriving g_test_instance;

void TestDriving::runTests(IGameDef *gamedef)
{
	TEST(testPedalsEase);
	TEST(testBackBrakesThenReverses);
	TEST(testSteersLessTheFasterItGoes);
	TEST(testHeldAtAStandstill);
	TEST(testGears);
	TEST(testHoldsBackLetGo);
	TEST(testNeverAgainstTheWheels);
}

static constexpr float DT = 1 / 60.f;

// `keys` held for so long, going at `pace`.
static Driver::Controls held(Driver &d, Drive keys, float pace, float seconds)
{
	Driver::Controls now;
	for (int i = 0; i < std::lround(seconds / DT); i++)
		now = d.step(keys, pace, DT);
	return now;
}

void TestDriving::testPedalsEase()
{
	Driver d({ 2 });
	const float half = held(d, Drive{ 1, 0, 0 }, 0, 0.2f).throttle;
	UTEST(half > 0.4f && half < 0.6f, "half way down at %f", half);
	UASSERT(held(d, Drive{ 1, 0, 0 }, 5, 0.3f).throttle == 1);
	UASSERT(held(d, Drive{ 0, 0, 0 }, 5, 0.15f).throttle == 0);
}

void TestDriving::testBackBrakesThenReverses()
{
	Driver d({ 2 });
	const Driver::Controls fast = held(d, Drive{ -1, 0, 0 }, 10, 0.5f);
	UASSERT(fast.brake == 1 && fast.throttle == 0);
	const Driver::Controls slow = held(d, Drive{ -1, 0, 0 }, 0.1f, 0.6f);
	UASSERT(slow.brake == 0 && slow.throttle == -1);
}

void TestDriving::testSteersLessTheFasterItGoes()
{
	Driver d({ 2 });
	const float parked = held(d, Drive{ 0, 1, 0 }, 0, 1).steer, town = held(d, Drive{ 0, 1, 0 }, 10, 1).steer,
			flat_out = held(d, Drive{ 0, 1, 0 }, 35, 1).steer;
	UTEST(parked > 0.59f && town < 0.3f && flat_out < 0.1f && flat_out > 0.05f, "%f, %f, %f", parked, town, flat_out);
	UASSERT(std::fabs(held(d, Drive{ 0, 0, 0 }, 10, 0.5f).steer) < 1e-4f);
}

void TestDriving::testHeldAtAStandstill()
{
	Driver d({ 2 });
	UASSERT(held(d, Drive{ 0, 0, 0 }, 0.1f, 0.5f).brake > 0.3f);
	UASSERT(held(d, Drive{ 0, 0, 0 }, 5, 0.5f).brake == 0); // rolling on, it's let
}

void TestDriving::testGears()
{
	Powertrain p({ 40000, { 10, 20 } });
	const float first = p.step(1, 2, DT);
	UASSERT(first > 4000 && p.step(0.5f, 2, DT) < first * 0.51f);
	UASSERT(p.step(1, 9.5f, DT) == 0); // changing up
	for (int i = 0; i < 12; i++)
		p.step(1, 9.5f, DT);
	const float second = p.step(1, 9.5f, DT);
	UTEST(second > 0 && second < first * 0.6f, "in second it pushes %f", second);
	UASSERT(p.step(1, 20.5f, DT) == 0); // past its most revs
	UASSERT(p.step(-1, 0, DT) < 0);
}

void TestDriving::testHoldsBackLetGo()
{
	Powertrain p({ 40000, { 10 } });
	UASSERT(p.step(0, 8, DT) < 0 && p.step(0, -8, DT) > 0 && p.step(0, 0, DT) == 0);
}

void TestDriving::testNeverAgainstTheWheels()
{
	Powertrain p({ 40000, { 10 } });
	UASSERT(p.step(-1, 6, DT) == 0 && p.step(1, -6, DT) == 0); // rolling the other way: the brakes'
	UASSERT(p.step(-1, 0.2f, DT) < 0);                          // at a crawl, it's driven back
}
