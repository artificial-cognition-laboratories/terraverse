// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"
#include "library/universe/entities/figure/figure.h"
#include <cmath>

using namespace figure;

namespace {
constexpr float S = FIGURE_SCALE;

// standing, arms hanging: the bones as the figure's built
Bones standing()
{
	Bones b;
	b.hips.at = v3f(0, HIP_HEIGHT * S, 0);
	b.chest.at = v3f(0, HIPS_TALL * S, 0);
	b.head.at = v3f(0, CHEST_TALL * S, 0);
	for (int side : { 0, 1 }) {
		b.upper[side].at = v3f((side ? -1 : 1) * SHOULDER_OUT * S, SHOULDER_UP * S, 0);
		b.fore[side].at = v3f(0, -UPPER_ARM * S, 0);
		b.hand[side].at = v3f(0, -FOREARM * S, 0);
	}
	return b;
}

// where a side's wrist is, in the figure's frame
v3f wrist(const Bones &b, int side)
{
	v3f at;
	(b.lower.matrix() * b.hips.matrix() * b.chest.matrix() * b.upper[side].matrix() * b.fore[side].matrix() * b.hand[side].matrix()).transformVect(at);
	return at;
}
} // namespace

TEST_CASE("AGuardBringsTheHandsUpBeforeTheChest")
{
	const Bones stood = standing();
	const Bones up = guard(stood, 1, 0);
	CHECK(wrist(guard(stood, 0, 0), 0).getDistanceFrom(wrist(stood, 0)) < 0.01f);
	for (int side : { 0, 1 }) {
		CHECK(wrist(up, side).Y > wrist(stood, side).Y + 0.3f);
		CHECK(wrist(up, side).Z > 0.15f);
	}
	CHECK(up.shin[0].turn == stood.shin[0].turn);
}
