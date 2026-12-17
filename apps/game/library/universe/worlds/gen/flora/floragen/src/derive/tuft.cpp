// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/derive/tuft.h"
#include "library/universe/worlds/gen/flora/floragen/src/common/maths.h"
#include <algorithm>
#include <cmath>

namespace flora::tuft {

namespace {

using F3 = std::array<float, 3>;

// A tuft's draws: one stream from its seed, so the same tuft is the same tuft
struct Draws
{
	Rng rng;
	float in(float lo, float hi) { return lo + (hi - lo) * (float)(rng.next() >> 8) / (float)(1u << 24); }
};

struct Shape
{
	int blades, fertile, segments;
	float leaves;  // how high the blades reach, of the tuft's height
	float width;   // a voxel, blocks
	bool awns, spikelets;
};
Shape shapeOf(const Traits &t, int32_t grain);
void blade(mesh::Mesh &out, const Traits &t, const Shape &s, float height, Draws &d);
void stem(mesh::Mesh &out, const Traits &t, const Shape &s, float height, Draws &d);
void headed(mesh::Mesh &out, const Traits &t, const Shape &s, F3 at, F3 way, Draws &d);
void beam(mesh::Mesh &out, F3 from, F3 to, float half, Part part);

float f(fix v) { return (float)v / (float)ONE; }
F3 add(F3 a, F3 b) { return { a[0] + b[0], a[1] + b[1], a[2] + b[2] }; }
F3 times(F3 a, float k) { return { a[0] * k, a[1] * k, a[2] * k }; }
F3 crossed(F3 a, F3 b) { return { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] }; }
F3 normal(F3 a)
{
	const float l = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
	return l > 1e-6f ? times(a, 1 / l) : F3{ 0, 1, 0 };
}
// The way `lean` radians off straight up, toward `azimuth` round it
F3 leaning(float azimuth, float lean) { return { std::sin(lean) * std::cos(azimuth), std::cos(lean), std::sin(lean) * std::sin(azimuth) }; }

// at most a tuft's blades (a field's draws are its tufts': many thin ones, not a few full ones)
const int MOST_BLADES = 12;
const float FOOT = 0.06f;      // blocks round its foot its blades rise from
const float STEMS_LEAN = 0.5f; // of its splay, a fertile stem's (they stand straighter than the blades)
const float NO_HEADS = 0.05f;  // Bloom under this: a grass that hasn't headed
const float FOOT_SHADE = 0.7f; // of the sky a blade's foot has, among the rest

} // namespace

mesh::Mesh build(const Traits &traits, uint32_t seed, int32_t grain)
{
	mesh::Mesh out;
	out.leaf_grain = grain;
	const Shape s = shapeOf(traits, grain);
	const float height = f(traits.gene(Gene::Height));
	Draws d{ { seed * 0x9e3779b9u + 0x7f4a7c15u } };
	for (int i = 0; i < s.blades; i++)
		blade(out, traits, s, height, d);
	for (int i = 0; i < s.fertile; i++)
		stem(out, traits, s, height, d);
	// darker toward the ground: the sward shades its own foot (as derive/shade does a crown)
	for (mesh::Quad &q : out.quads)
		for (int k = 0; k < 4; k++)
			q.shade[k] = FOOT_SHADE + (1 - FOOT_SHADE) * std::clamp(q.corner[k][1] / std::max(height, 1e-3f), 0.f, 1.f);
	return out;
}

namespace {

Shape shapeOf(const Traits &t, int32_t grain)
{
	Shape s{};
	const float fine = std::clamp((float)grain / 16.f, 0.f, 1.f);
	const int blades = std::clamp(roundInt(t.gene(Gene::Stems)), 2, MOST_BLADES);
	s.blades = std::max(2, (int)std::lround(blades * (0.3f + 0.7f * fine)));
	const float bloom = f(t.gene(Gene::Bloom)); // (heads stand all year: green, ripe, then straw)
	s.fertile = bloom < NO_HEADS ? 0 : std::max(1, (int)std::lround(s.blades * bloom * 0.6f));
	s.segments = grain >= 16 ? 4 : grain >= 8 ? 3 : 2;
	s.leaves = s.fertile ? 0.6f : 1.f;
	s.width = 1.f / (float)grain;
	s.awns = grain >= 16 && t.gene(Gene::Awns) > ratio(1, 10);
	s.spikelets = t.gene(Gene::Spike) < HALF;
	return s;
}

// A blade: rising from round the foot, leaning out by its splay, arching over by its droop, a voxel across
void blade(mesh::Mesh &out, const Traits &t, const Shape &s, float height, Draws &d)
{
	const float azimuth = d.in(0, 6.2831853f), lean = f(t.gene(Gene::Splay)) * d.in(0.4f, 1.f);
	const float droop = f(t.gene(Gene::Droop)) * d.in(0.6f, 1.f);
	const float length = height * s.leaves * d.in(0.65f, 1.f);
	const float r = d.in(0, FOOT);
	F3 at{ r * std::cos(azimuth), 0, r * std::sin(azimuth) };
	const float step = length / (float)s.segments;
	for (int k = 0; k < s.segments; k++) {
		// (the droop comes on toward its tip, as a blade's weight does)
		const float bend = lean + droop * std::pow((k + 0.5f) / (float)s.segments, 1.5f);
		const F3 next = add(at, times(leaning(azimuth, std::min(bend, 2.6f)), step));
		beam(out, at, next, s.width / 2, Part::Leaf);
		at = next;
	}
}

// A fertile stem: straighter than the blades, to the tuft's height, its head at its top
void stem(mesh::Mesh &out, const Traits &t, const Shape &s, float height, Draws &d)
{
	const float azimuth = d.in(0, 6.2831853f), lean = f(t.gene(Gene::Splay)) * STEMS_LEAN * d.in(0.3f, 1.f);
	const float head = std::min(f(t.gene(Gene::Head)), height * 0.45f);
	const float length = height * d.in(0.85f, 1.f) - head;
	const float r = d.in(0, FOOT * 0.5f);
	const F3 foot{ r * std::cos(azimuth), 0, r * std::sin(azimuth) };
	const F3 way = leaning(azimuth, lean);
	const F3 top = add(foot, times(way, length));
	beam(out, foot, top, s.width / 2, Part::Leaf);
	headed(out, t, s, top, way, d);
}

/*
	A head at the top of its stem, going on its way: held up or nodding as Hang says (−1 hanging over, 1 straight up).
	Dense, it's a spike twice a stem's width (bristled with awns if it has them); open, a spray of short branches off
	the stem's top, each ending in a spikelet hanging from it.
*/
void headed(mesh::Mesh &out, const Traits &t, const Shape &s, F3 at, F3 way, Draws &d)
{
	const float length = f(t.gene(Gene::Head)), hang = f(t.gene(Gene::Hang));
	// nodding: turned down from its way by up to 150° as it hangs
	const float azimuth = std::atan2(way[2], way[0]);
	const float from_up = std::acos(std::clamp(way[1], -1.f, 1.f));
	const float nod = from_up + std::max(0.f, (1 - hang) / 2) * 2.6f * d.in(0.7f, 1.f);
	if (!s.spikelets) {
		const int pieces = 3;
		F3 here = at;
		for (int k = 0; k < pieces; k++) {
			const float bend = from_up + (nod - from_up) * (float)(k + 1) / (float)pieces;
			const F3 next = add(here, times(leaning(azimuth, bend), length / (float)pieces));
			beam(out, here, next, s.width, Part::Fruit);
			here = next;
		}
		if (s.awns) {
			const float awn = length * f(t.gene(Gene::Awns));
			for (int k = 0; k < 2; k++) {
				const float side = (k ? 0.35f : -0.35f);
				const F3 tip = add(here, times(leaning(azimuth + side, std::max(0.f, nod - 0.25f)), awn));
				beam(out, here, tip, s.width / 4, Part::Fruit);
			}
		}
		return;
	}
	// an open spray: a few branches from along its top, each leaning out and down, a spikelet at its end
	const int branches = s.width < 0.1f ? 5 : 3;
	for (int k = 0; k < branches; k++) {
		const float along = length * (float)k / (float)branches;
		const F3 from = add(at, times(way, along * 0.6f));
		const float out_by = d.in(0, 6.2831853f);
		const F3 tip = add(from, times(leaning(out_by, std::clamp(nod, 0.5f, 2.8f)), length * d.in(0.35f, 0.6f)));
		beam(out, from, tip, s.width / 4, Part::Leaf);
		beam(out, tip, add(tip, { 0, -s.width * 2, 0 }), s.width, Part::Fruit);
	}
}

// A square beam from `from` to `to`, `half` its half-width: its four sides and its end (counter-clockwise from outside)
void beam(mesh::Mesh &out, F3 from, F3 to, float half, Part part)
{
	const F3 way = normal(add(to, times(from, -1)));
	const F3 side = normal(std::fabs(way[1]) > 0.99f ? crossed(way, { 1, 0, 0 }) : crossed(way, { 0, 1, 0 }));
	const F3 up = crossed(side, way);
	const F3 offsets[4] = { times(side, half), times(up, half), times(side, -half), times(up, -half) };
	for (int k = 0; k < 4; k++) {
		const F3 a = offsets[k], b = offsets[(k + 1) % 4];
		mesh::Quad q;
		q.corner = { add(from, a), add(to, a), add(to, b), add(from, b) };
		q.normal = normal(add(a, b));
		q.part = part;
		// (its winding as its normal says: from outside, counter-clockwise)
		const F3 e1 = add(q.corner[1], times(q.corner[0], -1)), e2 = add(q.corner[2], times(q.corner[0], -1));
		const F3 n = crossed(e1, e2);
		if (n[0] * q.normal[0] + n[1] * q.normal[1] + n[2] * q.normal[2] < 0)
			std::swap(q.corner[1], q.corner[3]);
		out.quads.push_back(q);
	}
	mesh::Quad end;
	end.corner = { add(to, offsets[0]), add(to, offsets[1]), add(to, offsets[2]), add(to, offsets[3]) };
	end.normal = way;
	end.part = part;
	const F3 e1 = add(end.corner[1], times(end.corner[0], -1)), e2 = add(end.corner[2], times(end.corner[0], -1));
	const F3 n = crossed(e1, e2);
	if (n[0] * way[0] + n[1] * way[1] + n[2] * way[2] < 0)
		std::swap(end.corner[1], end.corner[3]);
	out.quads.push_back(end);
}

} // namespace

} // namespace flora::tuft
