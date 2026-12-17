// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/genes/bird.h"
#include "library/universe/entities/fauna/faunagen/src/rig/built.h"
#include <algorithm>
#include <cmath>

/*
	A bird from its genes. Everything is scaled from B, its body's length
	(rump to breast), so the genes are shapes and B alone is size.

	The body is an egg, tilted up by its posture, its middle a little over the
	hips. Its legs come out of the belly as a bird's do: the thigh hidden in
	the body, the shin (feathered, or bare on a wader) bending forward at the
	knee, the bare foot bone back from the heel, toes on the ground. Its wings
	lie folded along its flanks, its tail a flat fan off the rump, its beak
	the bare parts' colour.
*/
namespace fauna {

namespace {
using built::Built;
using built::lerp;
constexpr float PLUMAGE = 0.4f; // of its shape, what weighs as flesh: the rest is feathers and air

// A leg's bones from the hip, under `parent`.
Leg leg(Built &b, const Creature &c, int parent, v3f joint, float side, float girth, float chain, Girth paw);
// A folded wing along a flank, under `parent`.
Wing wing(Built &b, const Creature &c, int parent, v3f joint, float side, float depth);
} // namespace

Rig bird(const Creature &c)
{
	Built b;
	Rig &r = b.rig;
	r.plan = c.plan;

	const float B = get(c, Bird::Size), build = get(c, Bird::Build);
	const float D = B * lerp(0.4f, 0.58f, build); // the body's depth
	const float hw = D * lerp(0.4f, 0.52f, build); // its half-width
	const float chain = get(c, Bird::Legs) * B, gw = B * lerp(0.03f, 0.05f, build);
	const Girth paw{ gw * 0.9f, gw * 0.3f };
	const float rest = chain / 1.12f, hipY = rest + paw.half_tall;

	// the body, rump to breast, its middle under the hips: a bird's hips are high in its back, its thigh hidden in
	// its flank and its knee at its belly
	const float tilt = get(c, Bird::Posture);
	const v3f axis(0, std::sin(tilt), std::cos(tilt)), middle(0, hipY - 0.25f * D, 0.05f * B);
	r.rump = middle - axis * (0.5f * B);
	r.chest = middle + axis * (0.5f * B);
	r.flex = 0;
	r.wave = 0;
	r.torso.push_back(b.add(Part::Torso, -1, 0.5f * B, { hw * 0.6f, 0.36f * D }, { hw, 0.5f * D }, Region::Back));
	r.torso.push_back(b.add(Part::Torso, r.torso[0], 0.5f * B, { hw, 0.5f * D }, { hw * 0.72f, 0.4f * D }, Region::Back));

	for (float side : { -1.0f, 1.0f })
		r.legs.push_back(leg(b, c, r.torso[0], v3f(side * hw * 0.45f, hipY, 0), side, gw, chain, paw));
	r.gaits = get(c, Bird::Hops) > 0.5f ? std::vector<Gait>{ Gait::Hop } : std::vector<Gait>{ Gait::Walk, Gait::Run };

	// the wings, folded from the shoulders back along the flanks, their tips over the rump
	const v3f shoulder = middle + axis * (0.3f * B) + v3f(0, 0.12f * D, 0);
	for (float side : { -1.0f, 1.0f })
		r.wings.push_back(wing(b, c, r.torso[1], shoulder + v3f(side * hw * 1.02f, 0, 0), side, D));

	// the neck, from the top of the breast, drawn in by its curve; the head and beak
	const float H = get(c, Bird::Head) * B, N = get(c, Bird::Neck) * B, set = tilt + get(c, Bird::NeckSet) * (1 - 0.5f * tilt);
	const Girth skullBack{ H * lerp(0.3f, 0.36f, build), H * 0.38f }, skullFront{ H * 0.28f, H * 0.3f };
	r.neck_foot = r.chest + v3f(0, 0.2f * D, -0.05f * B);
	r.neck_rest = v3f(0, std::sin(set), std::cos(set)) * (N * (1 - 0.4f * get(c, Bird::NeckCurve)));
	const Girth neckFoot{ hw * 0.55f, 0.3f * D }, neckTop{ skullBack.half_wide * 0.75f, skullBack.half_tall * 0.75f };
	const Girth neckMid{ lerp(neckTop.half_wide, neckFoot.half_wide, 0.5f), lerp(neckTop.half_tall, neckFoot.half_tall, 0.5f) };
	r.neck.push_back(b.add(Part::Neck, r.torso[1], N / 2, neckFoot, neckMid, Region::Back));
	r.neck.push_back(b.add(Part::Neck, r.neck[0], N / 2, neckMid, neckTop, Region::Back));
	r.skull = b.add(Part::Skull, r.neck[1], H, skullBack, skullFront, Region::Face);
	// a deep beak is a cone; a flat one a bill, as wide at its tip as its root
	const float deep = std::clamp((get(c, Bird::BeakDepth) - 0.3f) / 0.9f, 0.0f, 1.0f);
	const Girth beakRoot{ H * 0.2f, get(c, Bird::BeakDepth) * H * 0.24f };
	r.snout = b.add(Part::Snout, r.skull, get(c, Bird::Beak) * H, beakRoot,
			{ beakRoot.half_wide * lerp(0.75f, 0.2f, deep), beakRoot.half_tall * 0.25f }, Region::Nose);
	r.snout_turn = get(c, Bird::BeakCurve);
	r.ear_rise = 0;

	// the tail: a flat fan off the rump
	const float T = get(c, Bird::Tail) * B, fan = get(c, Bird::TailFan) * B * 0.5f, thin = 0.04f * D;
	r.tail.push_back(b.add(Part::Fan, r.torso[0], T, { fan * 0.45f, thin }, { fan, thin }, Region::Wings));
	r.tail_droop = -get(c, Bird::TailSet);

	r.bob = get(c, Bird::HeadBob);
	r.mass = massOf(r.bones) * PLUMAGE;
	r.height = (r.neck_foot + r.neck_rest).Y + skullBack.half_tall;
	r.hip = rest;
	// small birds hop and scurry far past where a long-legged one would run: their legs are short for their speed
	r.top_froude = r.gaits.front() == Gait::Hop ? 6.0f : lerp(3.5f, 1.8f, build);
	return r;
}

namespace {
Leg leg(Built &b, const Creature &c, int parent, v3f joint, float side, float girth, float chain, Girth paw)
{
	Leg l{};
	l.front = false;
	l.fold = Fold::Bird;
	l.out = 0;
	l.splay = 0;
	l.side = side;
	l.joint = joint;
	l.rest = joint.Y - paw.half_tall;
	l.reach = chain;
	const float shank = 0.38f * chain, upper = 0.27f * chain, lower = chain - shank - upper;
	l.upper = b.add(Part::Upper, parent, upper, { girth * 1.6f, girth * 1.8f }, { girth * 1.2f, girth * 1.3f }, Region::Back);
	l.lower = b.add(Part::Lower, l.upper, lower, { girth * 1.2f, girth * 1.3f }, { girth * 0.6f, girth * 0.6f }, Region::Legs);
	l.meta = b.add(Part::Shank, l.lower, shank, { girth * 0.45f, girth * 0.45f }, { girth * 0.4f, girth * 0.4f }, Region::Feet);
	l.paw = b.add(Part::Paw, l.meta, get(c, Bird::Toes) * get(c, Bird::Size), paw, { paw.half_wide * 0.6f, paw.half_tall }, Region::Feet);
	return l;
}

Wing wing(Built &b, const Creature &c, int parent, v3f joint, float side, float depth)
{
	const float W = get(c, Bird::Wings) * get(c, Bird::Size), thin = 0.03f * depth;
	Wing w{ side, joint, -1, -1, -1 };
	w.arm = b.add(Part::Wing, parent, 0.25f * W, { thin, 0.28f * depth }, { thin, 0.34f * depth }, Region::Wings);
	w.fore = b.add(Part::Wing, w.arm, 0.3f * W, { thin, 0.34f * depth }, { thin, 0.3f * depth }, Region::Wings);
	w.hand = b.add(Part::Wing, w.fore, 0.45f * W, { thin, 0.3f * depth }, { thin, 0.07f * depth }, Region::Wings);
	return w;
}
} // namespace

} // namespace fauna
