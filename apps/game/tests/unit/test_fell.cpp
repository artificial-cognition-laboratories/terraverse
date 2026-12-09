// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"

#include "src/server/game/fell/judge.h"
#include "src/server/game/fell/log.h"
#include "src/server/game/fell/notch.h"
#include <cmath>
#include <set>
#include <tuple>

/*
	Felling (sprint 152): when a chopped trunk snaps and which way, what a swing
	takes, and the log a felled tree's laid as. The rules the server fells by.
*/
class TestFell : public TestBase {
public:
	TestFell() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestFell"; }

	void runTests(IGameDef *gamedef);

	void testWholeTrunkHolds();
	void testSnapsPartWayThrough();
	void testFallsTowardTheNotch();
	void testLeaningGoesSooner();
	void testNothingLeftSnaps();
	void testBiteLinesUp();
	void testLogIsRoundAndTapers();
};

static TestFell g_test_instance;

void TestFell::runTests(IGameDef *gamedef)
{
	TEST(testWholeTrunkHolds);
	TEST(testSnapsPartWayThrough);
	TEST(testFallsTowardTheNotch);
	TEST(testLeaningGoesSooner);
	TEST(testNothingLeftSnaps);
	TEST(testBiteLinesUp);
	TEST(testLogIsRoundAndTapers);
}

namespace {
constexpr double WOOD = 4e7, G = 9.81; // Pa (the choppy group's), m/s²
// a round trunk `radius` sixteenths about (0, 0), what's at x over `cut` chopped away
fell::judge::Layer trunk(double radius, double cut = 1e9)
{
	fell::judge::Layer out;
	for (s32 z = -16; z < 16; z++)
		for (s32 x = -16; x < 16; x++)
			if ((x + 0.5) * (x + 0.5) + (z + 0.5) * (z + 0.5) <= radius * radius && x + 0.5 < cut)
				out.push_back({ x, z });
	return out;
}
// how far in from +x (a share of its width) a trunk's chopped when it snaps, its load centred at (x, 0)
double snapsAt(double radius, double mass, double load_x)
{
	const fell::judge::Layer grown = trunk(radius);
	for (double cut = radius; cut > -radius; cut -= 1)
		if (fell::judge::judge(trunk(radius, cut), grown, { mass, load_x, 0 }, WOOD, G).snaps)
			return (radius - cut) / (2 * radius);
	return 1;
}
} // namespace

void TestFell::testWholeTrunkHolds()
{
	// a 0.5 m trunk carrying a ton over its middle: it asks a quarter of its strength (what it's built to spare)
	const fell::judge::Layer t = trunk(4);
	const fell::judge::Verdict v = fell::judge::judge(t, t, { 1000, 0, 0 }, WOOD, G);
	UASSERT(!v.snaps);
	UASSERT(std::fabs(v.used - 1 / fell::judge::SAFETY) < 0.01);
}

void TestFell::testSnapsPartWayThrough()
{
	// chopped in from one side, it goes about halfway through: fragile, never cut through (a trunk's own weight
	// asks little of it; the storms it's built for are what's left wanting)
	for (const double radius : { 4.0, 8.0, 12.0 }) {
		const double at = snapsAt(radius, 800 * radius / 4, 0);
		UASSERT(at >= 0.4 && at <= 0.6);
	}
}

void TestFell::testFallsTowardTheNotch()
{
	const fell::judge::Verdict v = fell::judge::judge(trunk(8, -2), trunk(8), { 2000, 0, 0 }, WOOD, G);
	UASSERT(v.snaps);
	UASSERT(v.way_x > 0.95); // (toward +x, where it was chopped)
	// leaning hard the other way, it goes that way instead
	const fell::judge::Verdict back = fell::judge::judge(trunk(8, 4), trunk(8), { 3000, -40, 0 }, WOOD, G);
	UASSERT(back.way_x < 0);
}

void TestFell::testLeaningGoesSooner()
{
	// a crown off to one side never makes it hold longer; on a thin trunk, a heavy one 3 m out goes much sooner
	UASSERT(snapsAt(8, 3000, 16) <= snapsAt(8, 3000, 0));
	UASSERT(snapsAt(4, 3000, 48) < snapsAt(4, 3000, 0));
}

void TestFell::testNothingLeftSnaps()
{
	const fell::judge::Verdict v = fell::judge::judge({}, trunk(4), { 100, 1, 0 }, WOOD, G);
	UASSERT(v.snaps);
	EXCEPTION_CHECK(std::invalid_argument, fell::judge::judge(trunk(4), {}, { 100, 0, 0 }, WOOD, G));
}

void TestFell::testBiteLinesUp()
{
	// bands on the notch's grid, wherever in it a swing's aimed
	UASSERT(fell::notch::band(5, 4) == std::make_pair(4, 7));
	UASSERT(fell::notch::band(-1, 4) == std::make_pair(-4, -1));
	// a block of wood at x 0..15: hit on its +x face, each row loses its outermost `deep`
	const auto ours = [](v3s32 c) { return c.X >= 0 && c.X < 16 && c.Z >= 0 && c.Z < 16 && c.Y >= 0 && c.Y < 16; };
	const std::vector<v3s32> bitten = fell::notch::bite(v3s32(15, 9, 8), v3s16(1, 0, 0), { 4, 6, 2 }, 48, ours);
	UASSERTEQ(size_t, bitten.size(), size_t(4 * 6 * 2));
	std::set<std::tuple<s32, s32, s32>> seen;
	for (const v3s32 &c : bitten) {
		UASSERT(c.X == 15 || c.X == 14);
		UASSERT(c.Y >= 8 && c.Y <= 11 && c.Z >= 5 && c.Z <= 10);
		seen.insert({ c.X, c.Y, c.Z });
	}
	UASSERTEQ(size_t, seen.size(), bitten.size());
	// what's chopped already isn't taken again: the next bite goes in further
	const auto less = [&](v3s32 c) { return ours(c) && !seen.count({ c.X, c.Y, c.Z }); };
	for (const v3s32 &c : fell::notch::bite(v3s32(13, 9, 8), v3s16(1, 0, 0), { 4, 6, 2 }, 48, less))
		UASSERT(c.X == 13 || c.X == 12);
	EXCEPTION_CHECK(std::invalid_argument, fell::notch::bite(v3s32(0, 0, 0), v3s16(0, 1, 0), { 4, 6, 2 }, 48, ours));
}

void TestFell::testLogIsRoundAndTapers()
{
	// along +x from (10, 5, 3): a 6 sixteenth round, then a 3: one block across each
	const std::vector<fell::log::Block> log = fell::log::lay(v3s16(10, 5, 3), 0, 1, { 6, 3 });
	UASSERTEQ(size_t, log.size(), size_t(2));
	UASSERT(log[0].at == v3s16(10, 5, 3) && log[1].at == v3s16(11, 5, 3));
	UASSERT(log[0].shape && log[0].cells > log[1].cells);
	// round: about π r² a slice, the same all along it
	UASSERT(std::fabs(log[0].cells / 16.0 - M_PI * 36) < 12);
	UASSERT(log[0].shape->has(v3s16(0, 8, 8)) && log[0].shape->has(v3s16(15, 8, 8)) && !log[0].shape->has(v3s16(8, 0, 0)));
	// along −z, a trunk wider than a block: runs side by side (the corners' blocks are outside its round)
	const std::vector<fell::log::Block> wide = fell::log::lay(v3s16(0, 0, 0), 2, -1, { 12 });
	UASSERTEQ(size_t, wide.size(), size_t(5));
	for (const fell::log::Block &b : wide)
		UASSERT(b.at.Z == 0 && std::abs(b.at.X) + std::abs(b.at.Y) <= 1);
	EXCEPTION_CHECK(std::invalid_argument, fell::log::lay(v3s16(0, 0, 0), 1, 1, { 4 }));
}
