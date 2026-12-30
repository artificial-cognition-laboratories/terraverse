// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/figure/src/reach.h"
#include "library/universe/entities/figure/src/catalogue.h"
#include "library/universe/entities/figure/src/pose.h"
#include <algorithm>
#include <cmath>

namespace figure {

namespace {
constexpr float S = FIGURE_SCALE;
constexpr float DEG = 180.f / 3.14159265f;
} // namespace

core::matrix4 axes(v3f x, v3f y, v3f z)
{
	core::matrix4 m;
	m[0] = x.X; m[1] = x.Y; m[2] = x.Z;
	m[4] = y.X; m[5] = y.Y; m[6] = y.Z;
	m[8] = z.X; m[9] = z.Y; m[10] = z.Z;
	return m;
}

void reach(Bones &b, int side, v3f wrist, v3f fingers, const core::matrix4 &chest)
{
	core::matrix4 undo_chest;
	chest.getInverse(undo_chest);
	undo_chest.transformVect(wrist);
	fingers = undo_chest.rotateAndScaleVect(fingers);
	const float x = side ? -1.f : 1.f;
	// out of reach, the shoulder comes forward on its collarbone, as far as one goes
	constexpr float SHRUGS = 0.15f; // nodes
	const v3f to = wrist - b.upper[side].at;
	const float over = to.getLength() - (UPPER_ARM + FOREARM) * S * 0.97f;
	if (over > 0)
		b.upper[side].at += to * (std::min(over, SHRUGS * S) / to.getLength());
	// elbows down and a little out, as a gun's held
	const ArmTo arm = armTo((wrist - b.upper[side].at) / S, v3f(0.5f * x, -1.f, -0.2f), UPPER_ARM, FOREARM);
	const core::matrix4 upper = axes(arm.x, arm.y, arm.z);
	b.upper[side].turn = upper.getRotationDegrees();
	b.fore[side].turn = v3f(arm.elbow * DEG, 0, 0);
	core::matrix4 elbow;
	elbow.setRotationDegrees(b.fore[side].turn);
	const core::matrix4 fore = upper * elbow;
	// the hand hangs along -y: turned so that's along the fingers
	fingers.normalize();
	const v3f y = fingers * -1.f;
	v3f across = fore.rotateAndScaleVect(v3f(1, 0, 0));
	across -= y * across.dotProduct(y);
	across.normalize();
	core::matrix4 undo_fore;
	fore.getInverse(undo_fore);
	b.hand[side].turn = (undo_fore * axes(across, y, across.crossProduct(y))).getRotationDegrees();
}

} // namespace figure
