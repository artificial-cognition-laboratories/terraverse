// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/gait/carry/biped.h"
#include <algorithm>
#include <cmath>

namespace fauna::carry {

namespace {
constexpr float PI = 3.14159265f;
constexpr float HELD = 1.45f;   // radians from hanging: arms held out ahead at the most
constexpr float SWING = 0.45f;  // radians: how far hanging arms swing at a walk
constexpr float RAISED = 2.7f;  // radians from hanging: a blow's arms at the top
constexpr float STRUCK = 0.85f; // and where it ends
constexpr float ELBOW = 0.25f;  // radians: a forearm bent ahead of its upper arm
constexpr float SWAY = 0.035f;  // of its height: how far a lurching trunk sways over each foot
constexpr float LOLL = 0.45f;   // how far a lurching head lolls to its side

v3f unit(v3f v);
float smooth(float t);
// Of a blow (0..1, 0 none), where its arms are, from hanging: raised, brought down, then back to `rest`.
float blow(float t, float rest);
} // namespace

Biped::Biped(Opts opts) : m_rig(opts.rig) {}

void Biped::step(const Carried &c, Pose &pose)
{
	const Rig &rig = m_rig;
	const BodyFrame &f = c.body;
	const v3f up(0, 1, 0), ahead = c.ahead, right = c.right;
	const float cycle = std::sin(2 * PI * c.phase);

	// The trunk, straight from the hips to the shoulders (not the walker's curve: a biped's spine stands over its
	// hips), its shoulders swaying over the foot it stands on as far as it lurches.
	const v3f hips = f.place(rig.rump);
	const v3f sway = right * (SWAY * rig.height * (0.3f + rig.lurch) * c.moved * cycle);
	const v3f chest = f.place(rig.chest) + sway;
	const float lower = rig.bones[size_t(rig.torso[0])].length, whole = lower + rig.bones[size_t(rig.torso[1])].length;
	const v3f waist = hips + (chest - hips) * (lower / whole);
	pose[size_t(rig.torso[0])] = { hips, waist, right };
	pose[size_t(rig.torso[1])] = { waist, chest, right };

	// The neck and head, the head lolling to a side as it lurches.
	const v3f foot = chest;
	const float N = rig.bones[size_t(rig.neck[0])].length + rig.bones[size_t(rig.neck[1])].length;
	const float loll = rig.lurch * LOLL * (0.5f + 0.5f * c.moved * std::sin(PI * c.phase + 0.6f));
	const v3f neckWay = unit(rig.neck_rest.Y * up + ahead * rig.neck_rest.Z + right * (loll * 0.5f * rig.neck_rest.getLength()));
	const v3f top = foot + neckWay * N, mid = foot + neckWay * (N / 2);
	pose[size_t(rig.neck[0])] = { foot, mid, right };
	pose[size_t(rig.neck[1])] = { mid, top, right };
	const v3f headUp = unit(up + right * loll + ahead * 0.1f);
	const Bone &skull = rig.bones[size_t(rig.skull)];
	pose[size_t(rig.skull)] = { top, top + headUp * skull.length, right };
	const v3f jaw = top + headUp * (0.2f * skull.length) + ahead * (0.55f * skull.to.half_tall);
	pose[size_t(rig.snout)] = { jaw, jaw + ahead * rig.bones[size_t(rig.snout)].length, right };

	// The arms: held out by its hold, swinging against its legs (less the further out they're held), or in a blow.
	const float rest = HELD * rig.hold;
	for (const Arm &arm : rig.arms) {
		const float swing = SWING * (1 - 0.7f * rig.hold) * c.moved * cycle * -arm.side;
		const float a = c.strike > 0 ? blow(c.strike, rest) : rest + swing;
		const auto along = [&](float angle) { return unit(-up * std::cos(angle) + ahead * std::sin(angle) + right * (0.12f * arm.side)); };
		const v3f shoulder = f.place(arm.joint) + sway;
		const v3f elbow = shoulder + along(a) * rig.bones[size_t(arm.upper)].length;
		const v3f wrist = elbow + along(a + ELBOW) * rig.bones[size_t(arm.lower)].length;
		pose[size_t(arm.upper)] = { shoulder, elbow, right };
		pose[size_t(arm.lower)] = { elbow, wrist, right };
		pose[size_t(arm.hand)] = { wrist, wrist + along(a + ELBOW + 0.1f) * rig.bones[size_t(arm.hand)].length, right };
	}
}

namespace {
v3f unit(v3f v)
{
	const float l = v.getLength();
	return l > 1e-9f ? v / l : v3f(0, 1, 0);
}

float smooth(float t)
{
	t = std::clamp(t, 0.0f, 1.0f);
	return t * t * (3 - 2 * t);
}

float blow(float t, float rest)
{
	if (t < 0.4f)
		return rest + (RAISED - rest) * smooth(t / 0.4f);
	if (t < 0.55f)
		return RAISED + (STRUCK - RAISED) * smooth((t - 0.4f) / 0.15f);
	return STRUCK + (rest - STRUCK) * smooth((t - 0.55f) / 0.45f);
}
} // namespace

} // namespace fauna::carry
