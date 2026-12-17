// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/gait/carry/bird.h"
#include "library/universe/entities/fauna/faunagen/src/gait/reach.h"
#include <algorithm>
#include <cmath>

namespace fauna::carry {

namespace {
constexpr float PI = 3.14159265f;
constexpr float HOLD = 0.6f;   // of each step, its head held still in the world; the rest it's thrust ahead
constexpr float PITCH = 0.12f; // radians: its face below level
constexpr float FLICK = 0.12f; // radians: how far its tail flicks as it steps

v3f unit(v3f v);
} // namespace

Bird::Bird(Opts opts) : m_rig(opts.rig) {}

void Bird::step(const Carried &c, Pose &pose)
{
	const Rig &rig = m_rig;
	const BodyFrame &f = c.body;
	const v3f up(0, 1, 0), ahead = c.ahead, right = c.right;
	const v3f rump = f.place(rig.rump), chest = f.place(rig.chest);
	const v3f spine = unit(chest - rump), back = unit(spine.crossProduct(right));

	// The head: where its neck holds it, a little steadier than the body; as it walks, held where it is in
	// the world through most of each step while the body comes on under it, then thrust ahead of it again.
	const v3f foot = f.place(rig.neck_foot);
	v3f head = f.place(rig.neck_foot + rig.neck_rest) - f.up * (c.bob * 0.5f);
	if (c.beats == 2) {
		const float s = c.phase * 2 - std::floor(c.phase * 2), t = std::clamp((s - HOLD) / (1 - HOLD), 0.0f, 1.0f);
		const float shift = s < HOLD ? 1 - 2 * s / HOLD : -1 + 2 * t * t * (3 - 2 * t); // +1 .. −1 held, back to +1 thrust
		head += ahead * (rig.bob * c.moved * shift * HOLD * c.stride / 4); // (a step is half a stride)
	}
	const float l0 = rig.bones[size_t(rig.neck[0])].length, l1 = rig.bones[size_t(rig.neck[1])].length;
	const v3f out = head - foot;
	if (out.getLength() > (l0 + l1) * 0.999f)
		head = foot + unit(out) * ((l0 + l1) * 0.999f);
	// a neck drawn in folds at its middle, forward
	const v3f mid = reach::twoBones(foot, head, l0, l1, ahead - up * 0.3f);
	pose[size_t(rig.neck[0])] = { foot, mid, right };
	pose[size_t(rig.neck[1])] = { mid, head, right };

	const v3f face = ahead * std::cos(PITCH) - up * std::sin(PITCH);
	const v3f brow = head + face * rig.bones[size_t(rig.skull)].length;
	pose[size_t(rig.skull)] = { head, brow, right };
	const float turn = PITCH + rig.snout_turn;
	const v3f bill = ahead * std::cos(turn) - up * std::sin(turn);
	pose[size_t(rig.snout)] = { brow, brow + bill * rig.bones[size_t(rig.snout)].length, right };

	// The wings, folded from the shoulder back along the body's line, their tips over the rump.
	for (const Wing &w : rig.wings) {
		const v3f shoulder = f.place(w.joint);
		const v3f elbow = shoulder + unit(-spine - back * 0.25f) * rig.bones[size_t(w.arm)].length;
		const v3f wrist = elbow + unit(-spine - back * 0.05f) * rig.bones[size_t(w.fore)].length;
		const v3f tip = wrist + unit(-spine + back * 0.1f) * rig.bones[size_t(w.hand)].length;
		pose[size_t(w.arm)] = { shoulder, elbow, right };
		pose[size_t(w.fore)] = { elbow, wrist, right };
		pose[size_t(w.hand)] = { wrist, tip, right };
	}

	// The tail, off the rump by its set, flicking up as each foot lands.
	if (!rig.tail.empty()) {
		const float set = -rig.tail_droop + FLICK * c.moved * std::sin(2 * PI * c.phase * float(c.beats));
		const v3f root = rump + back * (0.1f * rig.bones[size_t(rig.torso[0])].from.half_tall);
		const v3f way = unit(-spine * std::cos(set) + back * std::sin(set));
		pose[size_t(rig.tail[0])] = { root, root + way * rig.bones[size_t(rig.tail[0])].length, right };
	}
}

namespace {
v3f unit(v3f v)
{
	const float l = v.getLength();
	return l > 1e-9f ? v / l : v3f(0, 1, 0);
}
} // namespace

} // namespace fauna::carry
