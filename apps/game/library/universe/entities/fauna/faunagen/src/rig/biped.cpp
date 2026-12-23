// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/genes/biped.h"
#include "library/universe/entities/fauna/faunagen/src/rig/built.h"
#include <algorithm>
#include <cmath>

/*
	A two-legged walker from its genes, upright, with arms. Everything is scaled from H, its height standing
	straight, so the genes are shapes and H alone is size.

	Its hips are at its legs' length; its trunk rises from them to its shoulders, bent forward by its hunch, its
	neck and head on top. Its legs bend at the knee ahead, and stand on flat feet; its arms hang from its
	shoulders. Gaunt takes the flesh off: at its most only bones are left (a skeleton), each no thinner than the
	world's grain shows.
*/
namespace fauna {

namespace {
using built::Built;
using built::lerp;
constexpr float BONE = 0.028f; // m: the half-width of a bare bone, at the thinnest (about the world's grain)

// A leg from the hip, under `parent`.
Leg leg(Built &b, int parent, v3f joint, float side, float L, float flesh, float foot);
// An arm from the shoulder, under `parent`.
Arm arm(Built &b, int parent, v3f joint, float side, float A, float flesh);
} // namespace

Rig biped(const Creature &c)
{
	Built b;
	Rig &r = b.rig;
	r.plan = c.plan;

	const float H = get(c, Biped::Height), build = get(c, Biped::Build), gaunt = get(c, Biped::Gaunt);
	// how much of its flesh it has: a skeleton's bones alone, each a bone's width
	const float flesh = lerp(1.0f, 0.0f, gaunt) * lerp(0.85f, 1.25f, build);
	const auto girth = [&](float fleshed, float bone) { return std::max(bone, fleshed * flesh); };

	const float L = get(c, Biped::Legs) * H, foot = 0.035f * H;
	const float hipY = 0.93f * L + foot; // (its knees a little bent standing, as anyone's are: room to walk)
	const float Hh = get(c, Biped::Head) * H, N = get(c, Biped::Neck) * H;
	const float T = std::max(H - hipY - Hh - N, 0.2f * H); // the trunk, hips to shoulders
	const float hunch = get(c, Biped::Hunch);
	const v3f up(0, std::cos(hunch), std::sin(hunch)); // the trunk's line, bent forward

	// the trunk: the pelvis and belly, then the chest, shoulders broadest
	const float chestW = H * 0.125f, waistW = H * 0.095f, depth = H * 0.07f;
	r.rump = v3f(0, hipY, 0);
	r.chest = r.rump + up * T;
	r.flex = 0;
	r.wave = 0.6f; // its hips swing a little with its stride
	r.torso.push_back(b.add(Part::Torso, -1, 0.45f * T, { girth(waistW, BONE * 2.2f), girth(depth, BONE * 1.4f) },
			{ girth(waistW, BONE), girth(depth * 0.9f, BONE) }, Region::Back));
	// (a skeleton's ribs: a cage near a fleshed chest's size, its spine thin below it)
	r.torso.push_back(b.add(Part::Torso, r.torso[0], 0.55f * T, { girth(waistW * 1.05f, chestW * 0.75f), girth(depth * 1.05f, depth * 0.8f) },
			{ girth(chestW, chestW * 0.85f), girth(depth, depth * 0.7f) }, Region::Back));

	const float hipX = std::max(waistW * flesh * 0.55f, H * 0.05f);
	for (float side : { -1.0f, 1.0f })
		r.legs.push_back(leg(b, r.torso[0], v3f(side * hipX, hipY, 0), side, L, flesh, foot));
	r.gaits = { Gait::Walk, Gait::Run };

	// the arms, from the shoulders' corners
	const float A = get(c, Biped::Arms) * H;
	const float shoulderX = std::max(chestW * std::max(flesh, 0.8f), H * 0.07f) + 0.025f * H;
	for (float side : { -1.0f, 1.0f })
		r.arms.push_back(arm(b, r.torso[1], r.chest - up * (0.08f * T) + v3f(side * shoulderX, 0, 0), side, A, flesh));
	r.hold = get(c, Biped::Reach);
	r.lurch = get(c, Biped::Lurch);

	// the neck and head, on top
	const Girth neckGirth{ girth(H * 0.035f, BONE), girth(H * 0.035f, BONE) };
	r.neck_foot = r.chest;
	r.neck_rest = v3f(0, std::cos(hunch * 0.4f), std::sin(hunch * 0.4f) + 0.2f) * N;
	r.neck.push_back(b.add(Part::Neck, r.torso[1], N / 2, neckGirth, neckGirth, Region::Face));
	r.neck.push_back(b.add(Part::Neck, r.neck[0], N / 2, neckGirth, neckGirth, Region::Face));
	const Girth skull{ Hh * 0.42f, Hh * 0.5f };
	r.skull = b.add(Part::Skull, r.neck[1], Hh * 0.8f, { skull.half_wide * 0.85f, skull.half_tall * 0.85f }, skull, Region::Face);
	r.snout = b.add(Part::Snout, r.skull, Hh * 0.25f, { skull.half_wide * 0.6f, Hh * 0.12f }, { skull.half_wide * 0.5f, Hh * 0.1f }, Region::Face);
	r.snout_turn = 0;
	r.ear_rise = 0;
	r.tail_droop = 0;
	r.bob = 0;

	r.shag = surface(get(c, Biped::Shag));
	r.frost = surface(get(c, Biped::Frost));
	r.mass = massOf(r.bones) * lerp(1.0f, 0.35f, gaunt); // bones weigh less than the flesh their shape would hold
	r.height = H;
	r.hip = hipY - foot;
	// a lurching one barely runs; a light, steady one runs as a person does
	r.top_froude = lerp(2.2f, 0.45f, r.lurch);
	return r;
}

namespace {
Leg leg(Built &b, int parent, v3f joint, float side, float L, float flesh, float foot)
{
	Leg l{};
	l.front = false;
	l.fold = Fold::Hind; // its knee ahead
	l.side = side;
	l.joint = joint;
	l.rest = joint.Y - foot;
	l.reach = L;
	l.meta = -1;
	const float thigh = std::max(L * 0.085f * flesh, BONE), shin = std::max(L * 0.06f * flesh, BONE);
	l.upper = b.add(Part::Upper, parent, 0.5f * L, { thigh, thigh * 1.1f }, { shin * 1.1f, shin * 1.15f }, Region::Legs);
	l.lower = b.add(Part::Lower, l.upper, 0.5f * L, { shin * 1.1f, shin * 1.15f }, { shin * 0.8f, shin * 0.8f }, Region::Legs);
	const float footW = std::max(L * 0.06f, BONE * 1.4f);
	l.paw = b.add(Part::Paw, l.lower, L * 0.3f, { footW, foot }, { footW * 0.9f, foot * 0.7f }, Region::Feet);
	return l;
}

Arm arm(Built &b, int parent, v3f joint, float side, float A, float flesh)
{
	Arm a{ side, joint, -1, -1, -1 };
	const float upper = std::max(A * 0.09f * flesh, BONE), fore = std::max(A * 0.07f * flesh, BONE);
	a.upper = b.add(Part::Upper, parent, 0.42f * A, { upper, upper }, { fore * 1.1f, fore * 1.1f }, Region::Back);
	a.lower = b.add(Part::Lower, a.upper, 0.38f * A, { fore * 1.1f, fore * 1.1f }, { fore * 0.85f, fore * 0.85f }, Region::Face);
	const float hand = std::max(A * 0.06f, BONE * 1.3f);
	a.hand = b.add(Part::Paw, a.lower, 0.2f * A, { hand, hand * 0.45f }, { hand * 0.8f, hand * 0.35f }, Region::Face);
	return a;
}
} // namespace

} // namespace fauna
