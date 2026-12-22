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

// A tuft as voxels: its grid, and what's drawn on it
struct Grid
{
	int n, tall;   // columns each way of its footprint, and voxels up
	float voxel;   // blocks
	// a column's middle, blocks from the footprint's (x or z)
	float at(int c) const { return ((float)c + 0.5f) * voxel - (float)n * voxel / 2; }
	bool in(int x, int z) const { return x >= 0 && z >= 0 && x < n && z < n; }
};

void blade(mesh::Mesh &out, const Grid &g, int x, int z, int length, float splay, Draws &d);
void stem(mesh::Mesh &out, const Traits &t, const Grid &g, int x, int z, Draws &d);
void run(mesh::Mesh &out, const Grid &g, int x, int z, int from, int to, Part part);

float f(fix v) { return (float)v / (float)ONE; }
F3 add(F3 a, F3 b) { return { a[0] + b[0], a[1] + b[1], a[2] + b[2] }; }
F3 times(F3 a, float k) { return { a[0] * k, a[1] * k, a[2] * k }; }
F3 crossed(F3 a, F3 b) { return { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] }; }
F3 normal(F3 a)
{
	const float l = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
	return l > 1e-6f ? times(a, 1 / l) : F3{ 0, 1, 0 };
}
void beam(mesh::Mesh &out, F3 from, F3 to, float half, Part part);

const int MOST_BLADES = 12;    // a gene's most blades, to a half-block tuft
const float NO_HEADS = 0.05f;  // Bloom under this: a grass that hasn't headed
const float FOOT_SHADE = 0.7f; // of the sky a blade's foot has, among the rest

} // namespace

mesh::Mesh build(const Traits &traits, uint32_t seed, int32_t grain, Box box)
{
	mesh::Mesh out;
	out.leaf_grain = grain;
	const float voxel = 1.f / (float)std::max(1, grain);
	const Grid g{ std::max(1, (int)std::floor(box.across / voxel + 1e-3f)), std::max(1, (int)std::floor(box.height / voxel + 1e-3f)), voxel };
	Draws d{ { seed * 0x9e3779b9u + 0x7f4a7c15u } };
	// its blades, as many as its gene says to a half-block tuft (by its area, the finer the more), each its own column
	const float fine = std::clamp((float)grain / 16.f, 0.f, 1.f);
	const int gene = std::clamp(roundInt(traits.gene(Gene::Stems)), 2, MOST_BLADES);
	const int columns = g.n * g.n;
	const int blades = std::clamp((int)std::lround(gene * (0.3f + 0.7f * fine) * box.across * box.across * 4), 1, columns);
	const float bloom = f(traits.gene(Gene::Bloom));
	const int fertile = bloom < NO_HEADS ? 0 : std::clamp((int)std::lround(blades * bloom * 0.6f), 1, blades);
	std::vector<int> order(columns);
	for (int i = 0; i < columns; i++)
		order[i] = i;
	for (int i = columns - 1; i > 0; i--)
		std::swap(order[i], order[(int)(d.rng.next() % (uint32_t)(i + 1))]);
	const float leaves = fertile ? 0.6f : 1.f, splay = f(traits.gene(Gene::Splay));
	for (int i = 0; i < blades; i++) {
		const int x = order[i] % g.n, z = order[i] / g.n;
		if (i < fertile)
			stem(out, traits, g, x, z, d);
		else
			blade(out, g, x, z, std::max(1, (int)std::lround(g.tall * leaves * d.in(0.65f, 1.f))), splay, d);
	}
	// darker toward the ground: the sward shades its own foot (as derive/shade does a crown)
	for (mesh::Quad &q : out.quads)
		for (int k = 0; k < 4; k++)
			q.shade[k] = FOOT_SHADE + (1 - FOOT_SHADE) * std::clamp(q.corner[k][1] / std::max(box.height, 1e-3f), 0.f, 1.f);
	return out;
}

namespace {

// A blade: up its column, stepping a voxel out from the middle every few as its splay leans it, while that's inside
void blade(mesh::Mesh &out, const Grid &g, int x, int z, int length, float splay, Draws &d)
{
	// the way out: from the middle, along whichever axis it's furthest off (a column at the middle, either)
	const float ox = (float)x - (g.n - 1) / 2.f, oz = (float)z - (g.n - 1) / 2.f;
	const bool along_x = std::fabs(ox) > std::fabs(oz) || (std::fabs(ox) == std::fabs(oz) && d.in(0, 1) < 0.5f);
	const int sign = (along_x ? ox : oz) > 0 || ((along_x ? ox : oz) == 0 && d.in(0, 1) < 0.5f) ? 1 : -1;
	const int every = std::max(2, (int)std::lround(6 * (1 - std::clamp(splay, 0.f, 1.f)) * d.in(0.7f, 1.3f)) + 2);
	int from = 0;
	while (from < length) {
		const int to = std::min(length, from + every);
		run(out, g, x, z, from, to, Part::Leaf);
		from = to;
		const int nx = along_x ? x + sign : x, nz = along_x ? z : z + sign;
		if (!g.in(nx, nz))
			continue; // (at its edge: straight on up)
		x = nx;
		z = nz;
	}
}

// A fertile stem: straight up its column to the tuft's height, its head the top of it: a spike in the stem's own
// column, or a spikelet a voxel to each side of its top that's inside
void stem(mesh::Mesh &out, const Traits &t, const Grid &g, int x, int z, Draws &d)
{
	const int head = std::clamp((int)std::lround(f(t.gene(Gene::Head)) / g.voxel), 1, std::max(1, g.tall / 2));
	run(out, g, x, z, 0, g.tall - head, Part::Leaf);
	if (t.gene(Gene::Spike) >= HALF) {
		run(out, g, x, z, g.tall - head, g.tall, Part::Fruit);
		return;
	}
	run(out, g, x, z, g.tall - head, g.tall, Part::Leaf);
	const int ways[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	for (const auto &w : ways)
		if (g.in(x + w[0], z + w[1]) && d.in(0, 1) < 0.6f) {
			const int at = g.tall - 1 - (int)(d.in(0, 1) * head);
			run(out, g, x + w[0], z + w[1], std::max(0, at - 1), at, Part::Fruit);
		}
}

// A column's voxels from `from` up to `to` (voxels from the ground), as one beam
void run(mesh::Mesh &out, const Grid &g, int x, int z, int from, int to, Part part)
{
	if (to <= from)
		return;
	beam(out, { g.at(x), (float)from * g.voxel, g.at(z) }, { g.at(x), (float)to * g.voxel, g.at(z) }, g.voxel / 2, part);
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
