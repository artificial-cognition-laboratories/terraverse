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

TEST_CASE("AGunIsLaidAlongTheViewAndTheRightHandIsOnItsGrip")
{
	for (const float pitch : { -0.4f, 0.f, 0.5f })
	for (const float sights : { 0.f, 1.f }) {
		const AimIn in{ .carry = Carry::LONG, .pitch = pitch, .sights = sights, .grip = v3f(0.3f, 0.05f, 0), .support = v3f(0.6f, 0.1f, 0), .top = 0.08f };
		const Aimed a = aim(standing(), in);
		v3f muzzle(1, 0, 0);
		muzzle = a.gun.rotateAndScaleVect(muzzle);
		CHECK(muzzle.Y == doctest::Approx(-std::sin(pitch)).epsilon(0.01));
		CHECK(muzzle.Z == doctest::Approx(std::cos(pitch)).epsilon(0.01));
		v3f grip = in.grip;
		a.gun.transformVect(grip);
		// (the wrist is the palm's half-length back from the grip)
		CHECK(wrist(a.bones, 0).getDistanceFrom(grip) < HAND_LONG * S);
		v3f support = *in.support;
		a.gun.transformVect(support);
		CHECK(wrist(a.bones, 1).getDistanceFrom(support) < HAND_LONG * S);
	}
}

TEST_CASE("DownTheSightsItsTopIsOnTheEyesLine")
{
	const AimIn in{ .carry = Carry::PISTOL, .pitch = 0, .sights = 1, .grip = v3f(0, 0, 0), .support = std::nullopt, .top = 0.05f };
	const Aimed a = aim(standing(), in);
	v3f top(0, in.top, 0), eye(0, HEAD_SIZE * 0.5f * S, 0);
	a.gun.transformVect(top);
	(standing().lower.matrix() * standing().hips.matrix() * standing().chest.matrix() * standing().head.matrix()).transformVect(eye);
	CHECK(std::abs(top.X - eye.X) < 0.01f);       // in the middle
	CHECK(std::abs(top.Y - eye.Y) < 0.03f);       // on the eye's line
	CHECK(top.Z > eye.Z + 0.3f);                  // out ahead
}
