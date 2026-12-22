// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/figure/src/aim.h"
#include "library/universe/entities/figure/src/catalogue.h"
#include "library/universe/entities/figure/src/pose.h"
#include <algorithm>
#include <cmath>

namespace figure {

namespace {
constexpr float S = FIGURE_SCALE;
constexpr float DEG = 180.f / 3.14159265f;

// Where the grip goes against the eye, along the view's right, up and ahead (nodes): ready at the hip, and down the
// sights (where up is taken off by the gun's top, so the sights sit on the eye's line)
// and how far the chest turns right, bringing the left shoulder forward to reach (degrees)
struct Place { v3f hip, sights; float turn; };
constexpr Place PLACES[] = {
	{ .hip = { 0.14f, -0.48f, 0.34f }, .sights = { 0, -0.015f, 0.40f }, .turn = 15 },   // PISTOL: low at the waist, then out at arm's length, both hands
	{ .hip = { 0.12f, -0.50f, 0.22f }, .sights = { 0, -0.02f, 0.26f }, .turn = 35 },    // LONG: at the hip, then the stock to the shoulder, a hand forward
};
constexpr float TURNS = 1; // which way about y turns the chest right

core::matrix4 axes(v3f x, v3f y, v3f z);
// One arm's bones reaching `wrist` (the figure's frame), its fingers along `fingers`.
void reach(Bones &b, int side, v3f wrist, v3f fingers, const core::matrix4 &chest);
}

Aimed aim(const Bones &posed, const AimIn &in)
{
	Aimed out{ .bones = posed, .gun = {} };
	const Place &p = PLACES[(size_t)in.carry];
	// the chest turned to bring the far shoulder round, the head turned back so it still looks where it did
	const core::matrix4 below = posed.lower.matrix() * posed.hips.matrix();
	const core::matrix4 head_was = below * posed.chest.matrix() * posed.head.matrix();
	out.bones.chest.turn.Y += p.turn * TURNS;
	const core::matrix4 chest = below * out.bones.chest.matrix();
	core::matrix4 undo_chest;
	chest.getInverse(undo_chest);
	const core::matrix4 head = undo_chest * head_was;
	out.bones.head.turn = head.getRotationDegrees();
	out.bones.head.at = head.getTranslation();
	v3f eye(0, HEAD_SIZE * 0.5f * S, 0);
	head_was.transformVect(eye);

	// the view, in the figure's frame: its heading is the figure's, so only the pitch turns it
	const v3f ahead(0, -std::sin(in.pitch), std::cos(in.pitch)), up(0, std::cos(in.pitch), std::sin(in.pitch)), right(1, 0, 0);
	const float t = std::clamp(in.sights, 0.f, 1.f);
	const v3f sights = p.sights - v3f(0, in.top, 0);
	const v3f off = p.hip + (sights - p.hip) * t;
	const v3f grip = eye + right * off.X + up * off.Y + ahead * off.Z;

	// the gun along the view: its muzzle (+x) ahead, its top (+y) up, its near side (+z) to the left
	const core::matrix4 turn = axes(ahead, up, ahead.crossProduct(up));
	v3f grip_turned = in.grip;
	grip_turned = turn.rotateAndScaleVect(grip_turned);
	out.gun = turn;
	out.gun.setTranslation(grip - grip_turned);

	// the right hand round the grip, its fingers ahead; the left under the support, or cupping the right
	const float palm = HAND_LONG * S * 0.5f;
	reach(out.bones, 0, grip - ahead * palm, ahead, chest);
	v3f support = in.support.value_or(in.grip);
	out.gun.transformVect(support);
	reach(out.bones, 1, support - up * palm * 0.6f - ahead * palm * 0.4f, ahead * 0.6f + right * 0.8f, chest);
	return out;
}

namespace {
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
} // namespace

} // namespace figure
