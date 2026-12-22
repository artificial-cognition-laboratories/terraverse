// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/sim/ground/ground.h"

#include "src/engine/platform/base/constants.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace ground {

Kind Ground::kind(const MapNode &n) const
{
	const ContentFeatures &f = m_ndef.get(n);
	if (!f.walkable)
		return Kind::None;
	return f.loose ? Kind::Loose : Kind::Solid;
}

int corner(const std::array<Column, 4> &around, size_t own, Joins joins)
{
	const int mine = around[own].top;

	// natural ground all round: one field, the fine heights' plain average,
	// held to what every column there can reach: no more than a block over the
	// lowest's top (a top rises at most into the cell over it), no more than
	// REACH under the highest's (how far a field cuts down). Both are the four
	// columns', not this one's, so every column at the corner agrees: a drop
	// is taken up by the high side cutting down, not a wall where they met.
	if (std::all_of(around.begin(), around.end(), [](const Column &c) { return c.natural(); })) {
		int sum = 0, low = around[0].top, high = around[0].top;
		for (const Column &c : around) {
			sum += c.fine();
			low = std::min(low, c.top);
			high = std::max(high, c.top);
		}
		return std::clamp(int(std::lround(sum / 4.0)), (high - REACH) * STEPS, std::max((high - REACH) * STEPS, (low + 1) * STEPS));
	}

	// the clusters: from the lowest up, a new one where a surface is more
	// than a block above its cluster's lowest (by their levels: a rise
	// moves a surface within its block, never across a cliff)
	std::array<int, 4> tops, fines;
	size_t n = 0;
	// loose ground never climbs what's solid (a block placed on it, a trunk, rock): only
	// a solid at or below its level joins the average; one above just keeps its face hidden
	// (only natural ground, if only that joins: a hole dug beside it is a hole, not a slope down into it)
	for (const Column &c : around)
		if (joins == Joins::Natural ? c.natural() : (c.kind == Kind::Loose || (c.kind == Kind::Solid && c.top <= mine))) {
			tops[n] = c.top;
			fines[n++] = c.kind == Kind::Loose ? c.fine() : c.top * STEPS;
		}
	// (by level, each its fine height alongside)
	std::array<size_t, 4> order{ 0, 1, 2, 3 };
	std::sort(order.begin(), order.begin() + n, [&](size_t a, size_t b) { return tops[a] < tops[b]; });
	int sum = 0, count = 0;
	for (size_t i = 0, start = 0; i < n; i++) {
		const int top = tops[order[i]], first = tops[order[start]];
		if (top - first > 1) {
			if (mine >= first && mine < top)
				break;
			start = i;
			sum = count = 0;
		}
		sum += fines[order[i]];
		count++;
	}
	// the nearest sixteenth of the cluster's average, within the two cells
	// the column's top may take (its own and the one above)
	int height = std::clamp(int(std::lround(double(sum) / count)), (mine - 1) * STEPS, (mine + 1) * STEPS);

	// a face hidden against a full block stays hidden
	for (size_t i = 0; i < 4; i++) {
		const Column &c = around[i];
		if (i != own && (c.top > mine || (c.top == mine && c.kind == Kind::Solid)))
			height = std::max(height, mine * STEPS);
	}
	return height;
}

bool Top::build(int ceiling)
{
	// field() at each voxel's middle, in whole 32nds of a sixteenth (exact: its corners are whole, its middles at odd
	// 32nds), rounded as lround does (halves away from zero): the same cells as the floats gave, without them (every
	// slice of a column's ground builds its own: a block's heights were most of their time here, sprint 135)
	const int h0 = corners[0], h1 = corners[1], h2 = corners[2], h3 = corners[3];
	const auto rounded = [](int twice32) { return twice32 >= 0 ? (twice32 + STEPS) / (2 * STEPS) : -((-twice32 + STEPS) / (2 * STEPS)); };
	bool crossed = false;
	for (int x = 0; x < STEPS; x++)
		for (int z = 0; z < STEPS; z++) {
			// the middle of its GRAIN × GRAIN, in 32nds of the block, and its height to the nearest GRAIN sixteenths
			const int gx = x / GRAIN * GRAIN, gz = z / GRAIN * GRAIN;
			const int fx = 2 * gx + GRAIN, fz = 2 * gz + GRAIN;
			const int twice32 = gx >= gz ? 2 * STEPS * h0 + fx * (h1 - h0) + fz * (h3 - h1)
					: 2 * STEPS * h0 + fz * (h2 - h0) + fx * (h3 - h2);
			const int fine = rounded(twice32);
			const int raw = fine >= 0 ? (fine + GRAIN / 2) / GRAIN * GRAIN : -((-fine + GRAIN / 2) / GRAIN * GRAIN);
			cells[x][z] = u8(std::clamp(raw, 0, ceiling));
			// (at its base, the block under takes it, if the field may run there)
			surface[x][z] = raw <= ceiling && (open > 0 ? raw > 0 : raw >= 0);
			crossed |= raw <= ceiling;
		}
	return crossed;
}

std::optional<Top> Top::slice(int k) const
{
	Top s = *this;
	for (int &c : s.corners)
		c += k * STEPS;
	for (auto &side : s.sides)
		for (int &c : side)
			c += k * STEPS;
	s.below = below + k;
	s.open = open - k;
	if (!s.build(STEPS))
		return std::nullopt;
	return s;
}

float Top::field(float x, float z) const
{
	auto h = [&](int i) { return float(corners[i]); };
	// split from corner 0 (0, 0) to corner 3 (1, 1)
	if (x >= z)
		return h(0) + x * (h(1) - h(0)) + z * (h(3) - h(1));
	return h(0) + z * (h(2) - h(0)) + x * (h(3) - h(2));
}

float Top::height(float x, float z) const
{
	auto voxel = [](float v) { return std::clamp(int(v * STEPS), 0, STEPS - 1); };
	return cells[voxel(x)][voxel(z)] / float(STEPS);
}

int Top::beside(int s, int k) const
{
	const float f = (k + 0.5f) / STEPS;
	const float line = sides[s][0] + f * (sides[s][1] - sides[s][0]);
	return std::max(0, int(std::floor(line)) - EDGE);
}

void Top::boxes(std::vector<aabb3f> &out) const
{
	auto at = [](int v) { return (v / float(STEPS) - 0.5f) * BS; };
	// rectangles of one height: a run along x, grown along z while the
	// rows past it are the same height there (flat ground is one box, not
	// a row each: physics built each block of it from thousands)
	std::array<std::array<bool, STEPS>, STEPS> taken{}; // [x][z]
	for (int z = 0; z < STEPS; z++)
		for (int x = 0; x < STEPS;) {
			if (taken[x][z]) {
				x++;
				continue;
			}
			const int h = cells[x][z];
			int end = x + 1;
			while (end < STEPS && !taken[end][z] && cells[end][z] == h)
				end++;
			int far = z + 1;
			auto same = [&](int row) {
				for (int i = x; i < end; i++)
					if (taken[i][row] || cells[i][row] != h)
						return false;
				return true;
			};
			while (far < STEPS && same(far))
				far++;
			for (int i = x; i < end; i++)
				for (int j = z; j < far; j++)
					taken[i][j] = true;
			if (h > 0)
				out.emplace_back(at(x), at(0), at(z), at(end), at(h), at(far));
			x = end;
		}
}

std::vector<std::vector<v3f>> Top::solids(int ceiling) const
{
	// corners 0 (0, 0), 1 (1, 0), 2 (0, 1), 3 (1, 1): split from 0 to 3, as field()
	struct Point { float x, z, h; };
	const auto corner = [&](int i) { return Point{ float(i & 1), float(i >> 1), float(corners[i]) }; };
	const auto between = [](const Point &a, const Point &b, float t) {
		return Point{ a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t, a.h + (b.h - a.h) * t };
	};
	// a polygon's part where `keep` (a linear test: its signed value) is ≥ 0
	const auto clip = [&](const std::vector<Point> &in, auto value) {
		std::vector<Point> out;
		for (size_t i = 0; i < in.size(); i++) {
			const Point &a = in[i], &b = in[(i + 1) % in.size()];
			const float va = value(a), vb = value(b);
			if (va >= 0)
				out.push_back(a);
			if ((va >= 0) != (vb >= 0))
				out.push_back(between(a, b, va / (va - vb)));
		}
		return out;
	};
	const auto at = [](float x, float h, float z) { return v3f(x - 0.5f, h / STEPS - 0.5f, z - 0.5f) * BS; };
	std::vector<std::vector<v3f>> out;
	for (const std::array<int, 3> &tri : { std::array<int, 3>{ 0, 1, 3 }, std::array<int, 3>{ 0, 3, 2 } }) {
		// where the field's over the base; then cut flat at the ceiling
		const std::vector<Point> ground = clip({ corner(tri[0]), corner(tri[1]), corner(tri[2]) }, [](const Point &p) { return p.h; });
		if (ground.size() < 3)
			continue;
		const std::vector<Point> under = clip(ground, [&](const Point &p) { return ceiling - p.h; });
		const std::vector<Point> over = clip(ground, [&](const Point &p) { return p.h - ceiling; });
		std::vector<v3f> points;
		float highest = 0;
		for (const Point &p : under) {
			points.push_back(at(p.x, 0, p.z));
			points.push_back(at(p.x, p.h, p.z));
			highest = std::max(highest, p.h);
		}
		for (const Point &p : over) {
			points.push_back(at(p.x, 0, p.z));
			points.push_back(at(p.x, float(ceiling), p.z));
			highest = ceiling;
		}
		if (highest > 0.01f) // (a sliver no higher than nothing isn't a solid)
			out.push_back(std::move(points));
	}
	return out;
}

shape::Shape Top::shape(int layer) const
{
	shape::Shape s;
	for (s16 x = 0; x < STEPS; x++)
		for (s16 z = 0; z < STEPS; z++) {
			const int h = std::clamp(int(cells[x][z]) - layer * STEPS, 0, STEPS);
			for (s16 y = 0; y < h; y++)
				s.set({ x, y, z }, true);
		}
	return s;
}

} // namespace ground
