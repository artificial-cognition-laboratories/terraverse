// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"

#include "src/client/world/frame/budget.h"
#include <chrono>
#include <thread>

/*
	The frame's budget for what can wait (client/world/frame/budget.h): its pool is the frame's slack, the frame
	aimed for less what the rest of a frame takes. Frames here are slept, so the times are rough; each check is
	far from its edge (a pool of ~12 ms against its floor of 1).
*/
class TestFrameBudget : public TestBase {
public:
	TestFrameBudget() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestFrameBudget"; }

	void runTests(IGameDef *gamedef);

	void testHitchForgotten();
	void testHeavyCounted();
};

static TestFrameBudget g_test_instance;

void TestFrameBudget::runTests(IGameDef *gamedef)
{
	TEST(testHitchForgotten);
	TEST(testHeavyCounted);
}

namespace {

const std::string SPENT = "a job"; // (kept: the budget names it by address)

// a frame aimed at 20 ms, 2 kept spare: the pool is 18 less what the rest takes, 1 at least, 15 at most
frame::Budget made()
{
	return frame::Budget(frame::Budget::Opts{ /* frame_us */ 20'000, /* margin_us */ 2'000, /* least_us */ 1'000, /* most_us */ 15'000 });
}

// one frame whose own work takes `ms`
void frameOf(frame::Budget &budget, int ms)
{
	budget.begin();
	std::this_thread::sleep_for(std::chrono::milliseconds(ms));
	budget.end();
}

} // namespace

// a world's start: a hitch (a shader built) among light frames doesn't hold the pool at its floor (sprint 158)
void TestFrameBudget::testHitchForgotten()
{
	frame::Budget budget = made();
	frameOf(budget, 1);
	frameOf(budget, 40); // the hitch
	for (int i = 0; i < 3; i++)
		frameOf(budget, 1);
	budget.begin();
	budget.charge(SPENT, 100); // (the first of a frame always has room)
	UASSERT(budget.room(10'000));
}

// frames heavy again and again are counted at once: a heavy frame isn't overfilled
void TestFrameBudget::testHeavyCounted()
{
	frame::Budget budget = made();
	frameOf(budget, 1);
	frameOf(budget, 16);
	frameOf(budget, 16);
	budget.begin();
	budget.charge(SPENT, 100); // (the first of a frame always has room)
	UASSERT(!budget.room(5'000));
	UASSERT(budget.room(500)); // (the floor: work still comes in)
}
