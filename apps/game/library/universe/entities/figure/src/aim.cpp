// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/figure/src/aim.h"
#include "library/universe/entities/figure/src/reach.h"
#include "library/universe/entities/figure/src/pose.h"
#include <algorithm>
#include <cmath>

namespace figure {

namespace {
constexpr float S = FIGURE_SCALE;
constexpr float DEG = 180.f / 3.14159265f;

// Where the grip goes against the eye, along the view's right, up and ahead (nodes): ready, low enough to see over
// and high enough that you see it and your hands work it (the picture's edge is 0.7 down for each node ahead of the face), and down the
// sights (where up is taken off by the gun's top, so the sights sit on the eye's line)
// and how far the chest turns right, bringing the left shoulder forward to reach (degrees)
struct Place { v3f hip, sights; float turn; };
constexpr Place PLACES[] = {
	{ .hip = { 0.15f, -0.19f, 0.60f }, .sights = { 0, -0.015f, 0.40f }, .turn = 15 },   // PISTOL: held out low, then at arm's length, both hands
	{ .hip = { 0.16f, -0.22f, 0.28f }, .sights = { 0, -0.02f, 0.26f }, .turn = 35 },    // LONG: under the arm, then the stock to the shoulder, a hand forward
};
// Brought down to be loaded: nearer and lower, rolled to bring its underside to the free hand, its muzzle up (degrees)
const v3f LOWERED(0.02f, -0.02f, -0.06f);
constexpr float ROLLS = 24, TIPS = 16;
const v3f POUCH(-0.16f, -0.72f, 0.12f); // from the eye, the body's right, up and ahead
constexpr float TURNS = 1; // which way about y turns the chest right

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
	const float down = std::clamp(in.lowered, 0.f, 1.f);
	const float t = std::clamp(in.sights, 0.f, 1.f) * (1 - down * 0.85f);
	const v3f sights = p.sights - v3f(0, in.top, 0);
	const v3f off = p.hip + (sights - p.hip) * t + LOWERED * down - v3f(0, 0, in.back);
	const v3f grip = eye + right * off.X + up * off.Y + ahead * off.Z;

	// the gun along the view: its muzzle (+x) ahead, its top (+y) up, its near side (+z) to the left
	const float tip = (in.rise + TIPS * down) / DEG, roll = ROLLS * down / DEG;
	const v3f along = ahead * std::cos(tip) + up * std::sin(tip);
	const v3f over = (up * std::cos(tip) - ahead * std::sin(tip)) * std::cos(roll) + right * std::sin(roll);
	const core::matrix4 turn = axes(along, over, along.crossProduct(over));
	v3f grip_turned = in.grip;
	grip_turned = turn.rotateAndScaleVect(grip_turned);
	out.gun = turn;
	out.gun.setTranslation(grip - grip_turned);

	// the right hand round the grip, its fingers ahead; the left under the support, or cupping the right
	const float palm = HAND_LONG * S * 0.5f;
	const auto moved = [&](v3f from, const std::optional<HandTo> &to) {
		if (!to)
			return from;
		v3f there = to->at.value_or(v3f());
		if (to->at)
			out.gun.transformVect(there);
		else
			there = eye + POUCH;
		return from + (there - from) * std::clamp(to->on, 0.f, 1.f);
	};
	reach(out.bones, 0, moved(grip, in.right) - along * palm, along, chest);
	v3f support = in.support.value_or(in.grip);
	out.gun.transformVect(support);
	reach(out.bones, 1, moved(support, in.left) - over * palm * 0.6f - along * palm * 0.4f, along * 0.6f + right * 0.8f, chest);
	return out;
}

} // namespace figure
