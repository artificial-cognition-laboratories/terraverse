// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/genes/quadruped.h"
#include "library/universe/entities/fauna/faunagen/src/rig/built.h"
#include <algorithm>
#include <cmath>

/*
	A four-legged body from its genes. Everything is scaled from S, the height
	at the shoulder, so the genes are shapes and S alone is size.

	Side on, the torso is a beam from the rump to the chest, its top at S over
	the front legs and S × (1 − slope) over the hind; D is its depth there, all
	of the shoulder's height the legs don't take. Each leg hangs from a joint a
	little below the torso's middle line and stands on a paw: a long flat sole
	(plantigrade), or toes at the end of a long cannon bone that lifts the
	heel off the ground (unguligrade), by Stance.
*/
namespace fauna {

namespace {
using built::Built;
using built::lerp;
constexpr float JOINT_IN = 0.45f; // how far up into the torso's depth a leg's joint is, from its underside

// A leg's bones, from its joint (at `joint`, standing `rest` over its ankle), under `parent`.
Leg leg(Built &b, const Creature &c, int parent, v3f joint, bool front, float side);
// Its horns or antlers, from the crown of a skull `length` long and `back` round at its back, if it has any.
void horns(Built &b, const Creature &c, int skull, float length, Girth back, float H);
// Tusks from its jaw, curling up (sprint 195), and a trunk hanging from its snout's end.
void tusks(Built &b, const Creature &c, int snout, float at, float snoutLength, Girth front, float H);
void trunk(Built &b, const Creature &c, int snout, float at, Girth front, float H);
// A chain of head bones from `at` along `d`, each segment curling `curve`/n about the head's crosswise line
// (toward its crown); `root` thick at the root, tapering by `taper`; each a HeadBone. → its end.
v3f chain(Built &b, int parent, v3f at, v3f d, float length, float curve, float root, float taper, int n, Region region);
} // namespace

Rig quadruped(const Creature &c)
{
	Built b;
	Rig &r = b.rig;
	r.plan = c.plan;

	const float S = get(c, Q::Shoulder), build = get(c, Q::Build);
	const float legF = get(c, Q::Legs) * S;
	const float D = S - legF;
	const float hipTop = S * (1 - get(c, Q::Slope));
	const float legH = std::max(hipTop - 0.8f * D, 0.4f * legF);
	const float Lt = get(c, Q::Length) * S;
	// the chest's half-width (a sprawler's body is wider than deep: it hangs between its legs)
	const float hw = D * lerp(0.3f, 0.55f, build) * (1 + get(c, Q::Sprawl));

	// the spine, rump to chest, through the middle of the torso's depth
	const float chestY = legF + 0.4f * D, rumpY = hipTop - 0.5f * D;
	r.rump = v3f(0, rumpY, -Lt / 2 - 0.25f * D);
	r.chest = v3f(0, chestY, Lt / 2 + 0.35f * D);
	const float spine = (r.chest - r.rump).getLength();
	r.flex = get(c, Q::Flex);
	const float sprawl = get(c, Q::Sprawl);
	r.wave = 1 + 4 * sprawl * sprawl; // a lizard's whole body swings its legs forward; a crocodile's high walk, less
	const float loinTall = D * lerp(0.4f, 0.56f, build); // slender bodies tuck up at the loin
	r.torso.push_back(b.add(Part::Torso, -1, spine * 0.3f, { hw * 0.8f, 0.45f * D }, { hw * 0.85f, 0.48f * D }, Region::Back));
	r.torso.push_back(b.add(Part::Torso, r.torso[0], spine * 0.35f, { hw * 0.85f, 0.48f * D }, { hw * 0.9f, loinTall }, Region::Back));
	r.torso.push_back(b.add(Part::Torso, r.torso[1], spine * 0.35f, { hw * 0.95f, 0.6f * D }, { hw * 0.75f, 0.5f * D }, Region::Back));

	// each leg's joint (the shoulder, the hip) high inside the torso, as an animal's are: its upper bone is wrapped in
	// the body, its elbow and stifle at the belly's line, and what shows below is the leg its genes say; a sprawled
	// one's at its flank, its upper bone out level from it
	const float legX = hw * lerp(0.62f, 0.95f, sprawl), frontJoint = legF + JOINT_IN * D, hindJoint = legH + JOINT_IN * D;
	// (in Foot's order)
	r.legs.push_back(leg(b, c, r.torso[2], v3f(-legX, frontJoint, Lt / 2), true, -1));
	r.legs.push_back(leg(b, c, r.torso[2], v3f(legX, frontJoint, Lt / 2), true, 1));
	r.legs.push_back(leg(b, c, r.torso[0], v3f(-legX, hindJoint, -Lt / 2), false, -1));
	r.legs.push_back(leg(b, c, r.torso[0], v3f(legX, hindJoint, -Lt / 2), false, 1));
	r.gaits = { Gait::Walk, Gait::Trot, Gait::Canter, Gait::Gallop };

	// the head, at the end of the neck
	const float H = get(c, Q::Head) * S, snout = get(c, Q::Snout);
	const Girth skullBack{ H * lerp(0.2f, 0.3f, build), H * 0.3f * (1 + 0.2f * build) };
	const Girth skullFront{ skullBack.half_wide * 0.9f, skullBack.half_tall * 0.85f };

	const float N = get(c, Q::Neck) * S, set = get(c, Q::NeckSet);
	r.neck_foot = v3f(0, chestY + 0.25f * D, Lt / 2 + 0.15f * D);
	r.neck_rest = v3f(0, std::sin(set), std::cos(set)) * N;
	const Girth neckFoot{ hw * 0.6f, 0.36f * D };
	// (thick to its middle: a neck is muscle, narrowing only near the head)
	const Girth neckMid{ lerp(skullBack.half_wide, neckFoot.half_wide, 0.65f), lerp(skullBack.half_tall, neckFoot.half_tall, 0.65f) };
	r.neck.push_back(b.add(Part::Neck, r.torso[2], N / 2, neckFoot, neckMid, Region::Back));
	r.neck.push_back(b.add(Part::Neck, r.neck[0], N / 2, neckMid, { skullBack.half_wide * 0.9f, skullBack.half_tall * 0.9f }, Region::Back));

	r.skull = b.add(Part::Skull, r.neck[1], H * (1 - snout), skullBack, skullFront, Region::Face);
	r.snout = b.add(Part::Snout, r.skull, H * snout, { skullFront.half_wide * 0.65f, skullFront.half_tall * 0.7f },
			{ skullFront.half_wide * 0.4f * (1 + 0.4f * build), skullFront.half_tall * 0.45f }, Region::Face);

	r.snout_turn = 0.15f;
	const float E = get(c, Q::Ears) * H;
	r.ear_rise = get(c, Q::EarSet);
	for (int i = 0; i < 2 && E > 0.02f * H; i++) // (a reptile has none)
		r.ears.push_back(b.add(Part::Ear, r.skull, E, { E * 0.28f, E * 0.07f }, { E * 0.1f, E * 0.04f }, Region::Ears));

	horns(b, c, r.skull, H * (1 - snout), skullBack, H);
	tusks(b, c, r.snout, H * (1 - snout), H * snout, skullFront, H);
	trunk(b, c, r.snout, H, skullFront, H);
	r.shag = surface(get(c, Q::Shag));
	r.frost = surface(get(c, Q::Frost));

	// the tail, from the top of the rump, in segments no longer than a tenth of its height
	const float T = get(c, Q::Tail) * Lt, root = get(c, Q::TailGirth) * S;
	r.tail_droop = lerp(1.1f, 0.3f, sprawl); // a lizard's trails along the ground
	if (T > 0.02f * S) {
		const int n = std::clamp(int(std::ceil(T / (0.12f * S))), 1, 6);
		int parent = r.torso[0];
		for (int i = 0; i < n; i++) {
			const float a = 1 - 0.55f * float(i) / n, z = 1 - 0.55f * float(i + 1) / n;
			parent = b.add(Part::Tail, parent, T / n, { root * a, root * a }, { root * z, root * z }, Region::Tail);
			r.tail.push_back(parent);
		}
	}

	r.bob = 0;
	r.mass = massOf(r.bones);
	r.height = std::max(S, (r.neck_foot + r.neck_rest).Y + skullBack.half_tall);
	r.hip = 0;
	for (const Leg &l : r.legs)
		r.hip += l.rest / r.legs.size();
	r.top_froude = lerp(24.0f, 7.0f, build) * lerp(1.0f, 0.15f, sprawl); // legs out to the side can't gallop
	return r;
}

namespace {
void horns(Built &b, const Creature &c, int skull, float length, Girth back, float H)
{
	const float L = get(c, Q::Horns) * H;
	if (L < 0.03f * H)
		return;
	const float curve = get(c, Q::HornCurve), spread = get(c, Q::HornSpread), set = get(c, Q::HornSet), antlers = get(c, Q::Antlers);
	constexpr int N = 4;
	const float seg = L / N;
	// thick at the root for a long horn (a ram's), slender for an antler
	const float root = H * 0.08f * (0.55f + 0.25f * std::min(get(c, Q::Horns), 2.0f)) * lerp(1.0f, 0.6f, antlers);
	const int tines = int(std::lround(antlers * 3));
	for (float side : { -1.0f, 1.0f }) {
		v3f at(side * back.half_wide * 0.55f, back.half_tall * 0.85f, length * 0.35f);
		v3f d(side * std::sin(spread), std::cos(set) * std::cos(spread), -std::sin(set) * std::cos(spread));
		int parent = skull;
		for (int i = 0; i < N; i++) {
			const float a = 1 - 0.85f * float(i) / N, z = 1 - 0.85f * float(i + 1) / N;
			// each segment curls a share of its curve: about the head's crosswise line, back and down and round
			const float t = curve / N, y = d.Y * std::cos(t) + d.Z * std::sin(t), zz = d.Z * std::cos(t) - d.Y * std::sin(t);
			d = v3f(d.X, y, zz);
			const v3f to = at + d * seg;
			parent = b.add(Part::Horn, parent, seg, { root * a, root * a }, { root * z, root * z }, Region::Nose);
			b.rig.horns.push_back({ parent, at, to });
			// an antler's tines, forward and up off its beam
			if (i < tines) {
				v3f tine = d * 0.25f + v3f(side * 0.1f, 0.7f, 0.65f);
				tine.normalize();
				const float tl = seg * lerp(0.6f, 1.2f, antlers);
				const int t_ = b.add(Part::Horn, parent, tl, { root * z * 0.7f, root * z * 0.7f }, { root * z * 0.3f, root * z * 0.3f }, Region::Nose);
				b.rig.horns.push_back({ t_, to, to + tine * tl });
			}
			at = to;
		}
	}
}

void tusks(Built &b, const Creature &c, int snout, float at, float snoutLength, Girth front, float H)
{
	const float L = get(c, Q::Tusks) * H;
	if (L < 0.05f * H)
		return;
	const float root = H * 0.07f * (0.7f + 0.3f * std::min(get(c, Q::Tusks), 2.0f));
	for (float side : { -1.0f, 1.0f }) {
		// from the jaw's corners, forward, out and down, then up as they curl
		v3f d(side * 0.3f, -0.55f, 0.78f);
		d.normalize();
		chain(b, snout, v3f(side * front.half_wide * 0.55f, -front.half_tall * 0.45f, at + snoutLength * 0.45f), d, L,
				get(c, Q::TuskCurve), root, 0.6f, 5, Region::Nose);
	}
}

void trunk(Built &b, const Creature &c, int snout, float at, Girth front, float H)
{
	const float L = get(c, Q::Trunk) * H;
	if (L < 0.1f * H)
		return;
	// down from the snout's end, its tip curling a little forward
	v3f d(0, -0.92f, 0.38f);
	d.normalize();
	chain(b, snout, v3f(0, -front.half_tall * 0.1f, at), d, L, 0.7f, front.half_wide * 0.42f, 0.55f, 6, Region::Face);
}

v3f chain(Built &b, int parent, v3f at, v3f d, float length, float curve, float root, float taper, int n, Region region)
{
	const float seg = length / n;
	for (int i = 0; i < n; i++) {
		const float a = 1 - taper * float(i) / n, z = 1 - taper * float(i + 1) / n;
		const float t = curve / n, y = d.Y * std::cos(t) + d.Z * std::sin(t), zz = d.Z * std::cos(t) - d.Y * std::sin(t);
		d = v3f(d.X, y, zz);
		const v3f to = at + d * seg;
		parent = b.add(Part::Horn, parent, seg, { root * a, root * a }, { root * z, root * z }, region);
		b.rig.horns.push_back({ parent, at, to });
		at = to;
	}
	return at;
}

Leg leg(Built &b, const Creature &c, int parent, v3f joint, bool front, float side)
{
	const float S = get(c, Q::Shoulder), build = get(c, Q::Build), stance = get(c, Q::Stance), sprawl = get(c, Q::Sprawl);
	Leg l{};
	l.front = front;
	l.splay = sprawl;
	l.fold = front ? Fold::Fore : Fold::Hind;
	l.side = side;
	l.joint = joint;

	const float gw = joint.Y * lerp(0.07f, 0.12f, build) * (front ? 1.0f : 1.25f); // a thigh is thicker than an arm
	const Girth pawGirth{ gw * 0.5f * (1 + 0.6f * (1 - stance)), gw * lerp(0.4f, 0.55f, stance) };
	l.rest = joint.Y - pawGirth.half_tall; // the ankle stands a paw's half-height off the ground

	// The chain is longer than the height it stands, bent at the joints; its share in the long foot
	// bones (meta) is what lifts a heel off the ground.
	// A sprawled leg stands its foot out to its side, and is that much longer
	l.out = sprawl * 1.3f * l.rest;
	const float chain = std::hypot(l.rest, l.out) * lerp(1.12f, 1.4f, sprawl), meta = lerp(0.0f, 0.3f, stance) * chain;
	const float upper = (chain - meta) * 0.52f, lower = chain - meta - upper;
	l.reach = chain;

	l.upper = b.add(Part::Upper, parent, upper, { gw, gw * 1.3f }, { gw * 0.65f, gw * 0.75f }, Region::Back);
	l.lower = b.add(Part::Lower, l.upper, lower, { gw * 0.6f, gw * 0.65f }, { gw * 0.42f, gw * 0.45f }, Region::Legs);
	l.meta = meta > 0.01f * S ? b.add(Part::Meta, l.lower, meta, { gw * 0.4f, gw * 0.42f }, { gw * 0.36f, gw * 0.38f }, Region::Legs) : -1;
	if (l.meta < 0)
		l.reach = upper + lower;
	l.paw = b.add(Part::Paw, l.meta >= 0 ? l.meta : l.lower, get(c, Q::Paws) * l.rest, pawGirth,
			{ pawGirth.half_wide * 0.9f, pawGirth.half_tall * 0.8f }, Region::Feet);
	return l;
}
} // namespace

} // namespace fauna
