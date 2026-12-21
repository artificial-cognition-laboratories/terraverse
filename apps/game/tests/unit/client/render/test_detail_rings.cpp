// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "src/client/render/map/detail/rings.h"
#include <cmath>

/*
	Terraverse: how finely the world's drawn (detail/sight.h): a voxel's never
	smaller than its pixels, and it's the finest that isn't; the near meshes'
	ladder (detail::Rings) doubles out from sixteenths to whole nodes, and holds
	a mesh's detail till the camera's well past the ring it crossed.
*/

namespace {
// a window 695 px high at 72°: a block a block off is about 478 px
const detail::Sight SIGHT = detail::Sight::of(695, 72 * M_PI / 180, 4);
} // namespace

TEST_CASE("DetailRings: a voxel is never smaller than its pixels, and is the finest that is not")
{
	CHECK(std::fabs(SIGHT.scale - 478) < 478 * 0.03f); // its rounding to a twelfth of an octave
	int was = -100;
	for (float d = 1; d < 100000; d *= 1.07f) {
		const int e = SIGHT.exponent(d);
		const float px = std::exp2((float)e) * SIGHT.scale / d;
		CHECK_MESSAGE(px >= SIGHT.pixels - 1e-3f, "at ", d, " blocks a voxel of 2^", e, " is ", px, " px");
		CHECK_MESSAGE(px / 2 < SIGHT.pixels, "at ", d, " blocks 2^", e, " isn't the finest that's ", SIGHT.pixels, " px");
		CHECK(e >= was); // coarser only further off
		was = e;
	}
	// in this window: sixteenths within ~7 blocks, whole blocks from ~60 to ~120
	CHECK(SIGHT.exponent(7) == -4);
	CHECK(SIGHT.exponent(100) == 0);
	CHECK(SIGHT.exponent(200) == 1);
}

TEST_CASE("DetailRings: the near ground is sixteenths all the way to the edge")
{
	// the near ground's sixteenths all the way out, the far view's smooth land from its edge (17 Dec 2026)
	detail::Rings rings(SIGHT);
	const v3s16 p(1, 2, 3);
	for (float d = 0; d < 400; d += 0.5f) {
		CHECK(rings.wanted(p, d) == 1);
		CHECK(rings.make(p, d) == 1);
	}
	rings.forget(p);
	CHECK(rings.wanted(p, 300) == 1);
}
