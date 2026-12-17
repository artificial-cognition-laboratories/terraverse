// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/figure/src/flight.h"
#include "library/universe/entities/figure/src/skeleton.h"
#include <algorithm>
#include <cmath>

namespace figure {

namespace {

// The whole body held straight: each limb at its rest (turned by nothing), arms a little out from its sides.
Bones held(const Bones &asked);

} // namespace

Bones FlightPose::step(float dt, const Bones &asked, bool flying, v3f velocity, float pitch)
{
	constexpr float COMES_IN = 4, LEANS = 3; // /s
	constexpr float FLAT_AT = 25;            // nodes/s: from here it's laid along its way
	constexpr float NECK = 1.2f;             // radians a head turns from the body, at most
	m_share += ((flying ? 1.f : 0.f) - m_share) * std::min(1.f, COMES_IN * dt);
	if (m_share < 1e-3f)
		return asked;
	const v3f up(0, 1, 0);
	core::quaternion lean; // (identity: upright)
	const float speed = velocity.getLength();
	if (flying && speed > 0.5f) {
		core::quaternion along;
		along.rotationFromTo(up, velocity / speed);
		lean.slerp(core::quaternion(), along, std::min(1.f, speed / FLAT_AT));
	}
	m_lean.slerp(m_lean, lean, std::min(1.f, LEANS * dt));
	Bones b = held(asked);
	// laid over about its middle, where it's held from, facing as the view does (not as a stride turned its hips)
	core::matrix4 turn;
	m_lean.getMatrix(turn);
	b.lower.turn = turn.getRotationDegrees();
	// its head to where it's looking, from the body as it's laid (hips and chest are held straight on it)
	const v3f look(0, -std::sin(pitch), std::cos(pitch));
	core::quaternion undo = m_lean;
	undo.makeInverse();
	core::quaternion head, from_body;
	from_body.rotationFromTo(v3f(0, 0, 1), undo * look);
	const float angle = std::acos(std::clamp((undo * look).Z, -1.f, 1.f));
	head.slerp(core::quaternion(), from_body, angle > NECK ? NECK / angle : 1.f);
	core::matrix4 neck;
	head.getMatrix(neck);
	b.head.turn = neck.getRotationDegrees();
	return blend(asked, b, m_share);
}

namespace {

Bones held(const Bones &asked)
{
	constexpr float ARMS_OUT = 8; // degrees
	Bones b = asked;
	b.hips.turn = b.chest.turn = v3f(0);
	for (const int side : { 0, 1 }) {
		b.thigh[side].turn = b.shin[side].turn = v3f(0);
		b.upper[side].turn = v3f(0, 0, side == 0 ? ARMS_OUT : -ARMS_OUT);
		b.fore[side].turn = b.hand[side].turn = v3f(0);
	}
	return b;
}

} // namespace

} // namespace figure
