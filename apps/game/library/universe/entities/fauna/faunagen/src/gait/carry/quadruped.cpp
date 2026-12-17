// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/gait/carry/quadruped.h"
#include <algorithm>
#include <cmath>

namespace fauna::carry {

namespace {
constexpr float PI = 3.14159265f;
constexpr float TAIL_STIFF = 9, EAR_STIFF = 26;

v3f unit(v3f v);
std::vector<float> lengths(const Rig &rig, const std::vector<int> &bones);
} // namespace

Quadruped::Quadruped(Opts opts) :
	m_rig(opts.rig),
	m_tail({ /* lengths */ lengths(opts.rig, opts.rig.tail), /* stiffness */ TAIL_STIFF })
{
	for (int ear : opts.rig.ears)
		m_ears.emplace_back(Chain::Opts{ /* lengths */ { opts.rig.bones[size_t(ear)].length }, /* stiffness */ EAR_STIFF });
}

void Quadruped::reset()
{
	m_tail.reset();
	for (Chain &ear : m_ears)
		ear.reset();
}

void Quadruped::step(const Carried &c, Pose &pose)
{
	const Rig &rig = m_rig;
	const BodyFrame &f = c.body;
	const v3f up(0, 1, 0), ahead = c.ahead, right = c.right;

	// The neck and head: the head is held steadier than the body under it.
	const v3f neckFoot = f.place(rig.neck_foot);
	const float neckLong = rig.bones[size_t(rig.neck[0])].length + rig.bones[size_t(rig.neck[1])].length;
	const v3f neckEnd = neckFoot + unit(f.place(rig.neck_foot + rig.neck_rest) - f.up * (c.bob * 0.7f) - neckFoot) * neckLong;
	const v3f neckMid = (neckFoot + neckEnd) / 2 + f.up * (0.06f * neckLong);
	pose[size_t(rig.neck[0])] = { neckFoot, neckMid, right };
	pose[size_t(rig.neck[1])] = { neckMid, neckEnd, right };

	const float set = std::atan2(rig.neck_rest.Y, rig.neck_rest.Z);
	const float pitch = 0.3f + 0.55f * set - 0.3f * std::asin(std::clamp(f.axis.Y, -1.0f, 1.0f)) - 0.25f * std::min(c.froude / 4, 1.0f);
	const v3f face = ahead * std::cos(pitch) - up * std::sin(pitch);
	const v3f nose = ahead * std::cos(pitch + rig.snout_turn) - up * std::sin(pitch + rig.snout_turn);
	const Bone &skull = rig.bones[size_t(rig.skull)];
	const v3f brow = neckEnd + face * skull.length;
	pose[size_t(rig.skull)] = { neckEnd, brow, right };
	pose[size_t(rig.snout)] = { brow, brow + nose * rig.bones[size_t(rig.snout)].length, right };
	const v3f crown = unit(face.crossProduct(right));
	for (size_t i = 0; i < m_ears.size(); i++) {
		const float side = i == 0 ? -1.0f : 1.0f;
		const v3f root = neckEnd + face * (skull.length * 0.3f) + crown * (skull.from.half_tall * 0.85f) + right * (side * skull.from.half_wide * 0.6f);
		const v3f hang = unit(right * (side * std::cos(rig.ear_rise)) + crown * std::sin(rig.ear_rise) - face * 0.35f);
		const std::vector<v3f> &ear = m_ears[i].step(c.dt, root, hang);
		pose[size_t(rig.ears[i])] = { ear[0], ear[1], unit(face.crossProduct(ear[1] - ear[0])) };
	}

	// Horns and antlers, held in the head
	for (const HeadBone &h : rig.horns) {
		const auto in = [&](v3f p) { return neckEnd + right * p.X + crown * p.Y + face * p.Z; };
		pose[size_t(h.bone)] = { in(h.from), in(h.to), right };
	}

	// The tail: carried higher the faster it goes, swaying as it walks.
	if (!rig.tail.empty()) {
		const float droop = rig.tail_droop * (1 - 0.45f * std::min(c.froude / 4, 1.0f));
		const v3f root = f.place(rig.rump) + f.up * (rig.bones[size_t(rig.torso[0])].from.half_tall * 0.5f);
		const v3f hang = unit(-f.axis * std::cos(droop) - f.up * std::sin(droop) + right * (0.15f * c.moved * std::sin(2 * PI * c.phase)));
		std::vector<v3f> tail = m_tail.step(c.dt, root, hang);
		// it lies along the ground rather than through it (a lizard's trails)
		for (size_t i = 1; i < tail.size(); i++) {
			const float half = rig.bones[size_t(rig.tail[i - 1])].to.half_tall;
			tail[i].Y = std::max(tail[i].Y, c.ground(tail[i].X, tail[i].Z) + half);
		}
		// (its width across, its top up: a bone pointing back has its side to the body's left)
		for (size_t i = 0; i < rig.tail.size(); i++)
			pose[size_t(rig.tail[i])] = { tail[i], tail[i + 1], -right };
	}
}

namespace {
v3f unit(v3f v)
{
	const float l = v.getLength();
	return l > 1e-9f ? v / l : v3f(0, 1, 0);
}

std::vector<float> lengths(const Rig &rig, const std::vector<int> &bones)
{
	std::vector<float> out;
	for (int b : bones)
		out.push_back(rig.bones[size_t(b)].length);
	return out;
}
} // namespace

} // namespace fauna::carry
