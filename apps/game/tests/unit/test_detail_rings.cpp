// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"

#include "src/engine/render/map/detail/rings.h"
#include <cmath>

/*
	Terraverse: how finely the world's drawn (detail/sight.h): a voxel's never
	smaller than its pixels, and it's the finest that isn't; the near meshes'
	ladder (detail::Rings) doubles out from sixteenths to whole nodes, and holds
	a mesh's detail till the camera's well past the ring it crossed.
*/
class TestDetailRings : public TestBase
{
public:
	TestDetailRings() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestDetailRings"; }

	void runTests(IGameDef *gamedef);

	void testVoxelsAreTheirPixels();
	void testSixteenthsToTheEdge();
};

static TestDetailRings g_test_instance;

void TestDetailRings::runTests(IGameDef *gamedef)
{
	TEST(testVoxelsAreTheirPixels);
	TEST(testSixteenthsToTheEdge);
}

namespace {
// a window 695 px high at 72°: a block a block off is about 478 px
const detail::Sight SIGHT = detail::Sight::of(695, 72 * M_PI / 180, 4);
} // namespace

void TestDetailRings::testVoxelsAreTheirPixels()
{
	UASSERT(std::fabs(SIGHT.scale - 478) < 478 * 0.03f); // its rounding to a twelfth of an octave
	int was = -100;
	for (float d = 1; d < 100000; d *= 1.07f) {
		const int e = SIGHT.exponent(d);
		const float px = std::exp2((float)e) * SIGHT.scale / d;
		UTEST(px >= SIGHT.pixels - 1e-3f, "at %.0f blocks a voxel of 2^%d is %.2f px", d, e, px);
		UTEST(px / 2 < SIGHT.pixels, "at %.0f blocks 2^%d isn't the finest that's %g px", d, e, SIGHT.pixels);
		UASSERT(e >= was); // coarser only further off
		was = e;
	}
	// in this window: sixteenths within ~7 blocks, whole blocks from ~60 to ~120
	UASSERTEQ(int, SIGHT.exponent(7), -4);
	UASSERTEQ(int, SIGHT.exponent(100), 0);
	UASSERTEQ(int, SIGHT.exponent(200), 1);
}

void TestDetailRings::testSixteenthsToTheEdge()
{
	// the near ground's sixteenths all the way out, the far view's smooth land from its edge (17 Dec 2026)
	detail::Rings rings(SIGHT);
	const v3s16 p(1, 2, 3);
	for (float d = 0; d < 400; d += 0.5f) {
		UASSERTEQ(int, rings.wanted(p, d), 1);
		UASSERTEQ(int, rings.make(p, d), 1);
	}
	rings.forget(p);
	UASSERTEQ(int, rings.wanted(p, 300), 1);
}
