// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/figure/src/seated.h"
#include "library/universe/entities/figure/src/skeleton.h"
#include <algorithm>
#include <cmath>

namespace figure {

Bones seated(const Bones &asked, const Seat &seat, float pitch)
{
	constexpr float LEANS_BACK = 10, THIGH_UP = 84, KNEE = 14; // degrees
	constexpr float ARM_OUT = 62, ELBOW = 22, HANDS_IN = 6;
	constexpr float NECK = 1.2f; // radians a head turns from the body, at most
	Bones b = asked;
	const v3f hip(0, HIP_HEIGHT * FIGURE_SCALE, 0);
	b.hips.at = hip;
	b.hips.turn = v3f(-LEANS_BACK, 0, 0);
	b.chest.turn = v3f(0);
	for (const int side : { 0, 1 }) {
		const float x = side ? -1.f : 1.f;
		b.thigh[side] = { v3f(HIP_WIDE * x, HIP_HEIGHT, 0) * FIGURE_SCALE, v3f(-THIGH_UP, 0, 0) };
		b.shin[side].turn = v3f(KNEE, 0, 0);
		b.upper[side].turn = v3f(-ARM_OUT, 0, -HANDS_IN * x);
		b.fore[side].turn = v3f(-ELBOW, 0, 0);
		b.hand[side].turn = v3f(0);
	}
	// turned and tipped with the seat, about its hips: they stay on it
	const v3f right = seat.up.crossProduct(seat.ahead);
	core::matrix4 turn;
	turn[0] = right.X; turn[1] = right.Y; turn[2] = right.Z;
	turn[4] = seat.up.X; turn[5] = seat.up.Y; turn[6] = seat.up.Z;
	turn[8] = seat.ahead.X; turn[9] = seat.ahead.Y; turn[10] = seat.ahead.Z;
	b.lower.turn = turn.getRotationDegrees();
	b.lower.at = hip - turn.rotateAndScaleVect(hip);
	// its head to where it's looking, as far round as a neck goes
	core::matrix4 parents = b.lower.matrix() * b.hips.matrix() * b.chest.matrix(), undo, view;
	parents.setTranslation(v3f(0));
	parents.getInverse(undo);
	view.setRotationRadians(v3f(pitch, 0, 0));
	const core::matrix4 wanted = undo * view;
	const float round = std::acos(std::clamp(wanted.rotateAndScaleVect(v3f(0, 0, 1)).Z, -1.f, 1.f));
	Bones square = b, looking = b;
	square.head.turn = v3f(0);
	looking.head.turn = wanted.getRotationDegrees();
	return round > NECK ? blend(square, looking, NECK / round) : looking;
}

} // namespace figure
