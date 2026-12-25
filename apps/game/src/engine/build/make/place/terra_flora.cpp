// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/make/place/terra_flora.h"
#include "src/engine/build/make/place/terra_leaves.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/build/define/content/nodedef.h"
#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <stdexcept>
#include <unordered_map>

namespace terra {

content_t PlantBlocks::of(flora::Part part) const
{
	switch (part) {
	case flora::Part::Wood:
	case flora::Part::Branch: return wood;
	case flora::Part::Flesh: return flesh;
	case flora::Part::Flower: return flower;
	default: return leaf;
	}
}

PlantBlocks plantBlocks(const NodeDefManager *ndef)
{
	const auto need = [&](const char *name) {
		content_t c;
		if (!ndef->getId(name, c))
			throw BaseException(std::string("terra: the game has no ") + name + " (plants are made of it)");
		return c;
	};
	return { need("core:plant_wood"), need("core:plant_leaf"), need("core:plant_flesh"), need("core:plant_flower"),
		need("core:growth") };
}

// 16 hues × 16 shades (4 saturations × 4 values): its rows are shades, its columns hues
static const std::array<u32, 256> &palette()
{
	static const std::array<u32, 256> table = [] {
		std::array<u32, 256> out{};
		static const float S[4] = { 0.12f, 0.35f, 0.6f, 0.85f }, V[4] = { 0.28f, 0.48f, 0.7f, 0.92f };
		for (int i = 0; i < 256; i++) {
			const float h = (i % 16) / 16.f * 6, s = S[(i / 16) % 4], v = V[i / 64];
			const int sector = (int)h % 6;
			const float f = h - (int)h, p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
			const float rgb[6][3] = { { v, t, p }, { q, v, p }, { p, v, t }, { p, q, v }, { t, p, v }, { v, p, q } };
			const auto byte = [](float c) { return (u32)std::lround(c * 255); };
			out[i] = (byte(rgb[sector][0]) << 16) | (byte(rgb[sector][1]) << 8) | byte(rgb[sector][2]);
		}
		return out;
	}();
	return table;
}

u32 paletteColour(u8 index)
{
	return palette()[index];
}

u8 paletteIndex(u32 rgb)
{
	int best = 0;
	long nearest = LONG_MAX;
	for (int i = 0; i < 256; i++) {
		const u32 c = palette()[i];
		long d = 0;
		for (int k = 0; k < 3; k++) {
			const long a = (long)((rgb >> (16 - 8 * k)) & 255) - (long)((c >> (16 - 8 * k)) & 255);
			d += a * a * (k == 1 ? 4 : 2); // (green counts most to the eye)
		}
		if (d < nearest) {
			nearest = d;
			best = i;
		}
	}
	return (u8)best;
}

static s32 flooredDiv(s32 a, s32 b)
{
	return a >= 0 ? a / b : -((-a + b - 1) / b);
}

namespace {

using flora::fix;
constexpr fix ONE = terragen::ONE;
constexpr fix INFLATE = ONE / 4; // sixteenths a beam's cut wider each way: a thin one cut at a slant stays one piece

// A beam in sixteenths from the foot node's low corner, turned as the plant stands.
struct Cut
{
	flora::V from, way, side, up; // sixteenths, and units
	fix length, half;
	flora::Part part;
};

Cut cutOf(const flora::Beam &b, int32_t grain, int turn, bool mirror, int rise)
{
	const auto turned = [&](flora::V v) {
		if (mirror)
			v.x = -v.x;
		for (int k = 0; k < turn; k++)
			v = { -v.z, v.y, v.x };
		return v;
	};
	const fix per = shape::STEPS / grain; // sixteenths a voxel spans (grains are powers of two)
	// (x and z from the foot's middle, y a voxel's middle half a voxel over its floor: flora's own, as the mesh's)
	const auto inSixteenths = [&](flora::V v) {
		const flora::V t = turned(v);
		return flora::V{ t.x * per + shape::STEPS / 2 * ONE, t.y * per + per * ONE / 2 + rise * ONE, t.z * per + shape::STEPS / 2 * ONE };
	};
	const flora::V from = inSixteenths(b.from), to = inSixteenths(b.to);
	const int64_t dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
	return { from, turned(b.way), turned(b.side), turned(b.up), (fix)terragen::isqrt((uint64_t)(dx * dx + dy * dy + dz * dz)),
		b.half * per + INFLATE, b.part };
}

fix dot(int64_t x, int64_t y, int64_t z, flora::V n)
{
	return (fix)((x * n.x + y * n.y + z * n.z) >> 16);
}

} // namespace

namespace {

using shape::STEPS;
// A node a plant's wood reaches into: its sixteenths as rows along x, a row a (y, z) (a shape::Shape is made of it
// only if it's written partial), and how many of them each part fills
struct CutNode
{
	v3s16 at;
	std::array<u16, STEPS * STEPS> rows{};
	std::array<s32, (int)flora::Part::Count> parts{};
};
constexpr u16 FULL = 0xFFFF;
// A tree's wood's cells to a block, as it's laid in the map (2026-12-22: quarters, a tree drawn at 1/4 m; STEPS, its
// sixteenths). Its crown's drawn at the same (client/views/game/plants).
constexpr s32 WOOD_GRAIN = 4;
// Its rows laid on WOOD_GRAIN's grid.
void coarsen(CutNode &n);

// A beam's three tests as bounds along a row, worked out once a beam (reach)
struct Reach
{
	struct Bound
	{
		double k, inverse; // along x; 1 / k, 0 when it's flat along the row
		double m, y, z;    // the rest: m + py * y + pz * z
		double least, most;
	};
	std::array<Bound, 3> bounds;
	double py, pz; // a row's middle from the beam's start, less its y or z in sixteenths
};
Reach reachOf(const Cut &c);
std::pair<s32, s32> reach(const Reach &r, s32 y, s32 z, s32 x0, s32 x1);

// The nodes a plant's wood fills, stood at `foot` as `pose` says: only the part between `lo` and `hi` (nodes).
std::unordered_map<u64, CutNode> cut(const flora::Grown &plant, v3s16 foot, int turn, bool mirror, int rise, v3s16 lo, v3s16 hi)
{
	std::unordered_map<u64, CutNode> nodes;
	const auto keyOf = [](v3s16 p) { return ((u64)(u16)p.X << 32) | ((u64)(u16)p.Y << 16) | (u64)(u16)p.Z; };
	// the area's nodes, in sixteenths from the foot node's corner: what's outside is never written
	const s32 lo_s[3] = { (lo.X - foot.X) * STEPS, (lo.Y - foot.Y) * STEPS, (lo.Z - foot.Z) * STEPS };
	const s32 hi_s[3] = { (hi.X - foot.X + 1) * STEPS, (hi.Y - foot.Y + 1) * STEPS, (hi.Z - foot.Z + 1) * STEPS };
	CutNode *last_node = nullptr;
	u64 last_key = 0;
	for (const flora::Beam &beam : plant.wood) {
		const Cut c = cutOf(beam, plant.graph.grain, turn, mirror, rise);
		const Reach bounds = reachOf(c);
		// its box, the chunk's part of it
		s32 a[3], b[3];
		for (int k = 0; k < 3; k++) {
			const auto of = [](flora::V v, int k) { return k == 0 ? v.x : k == 1 ? v.y : v.z; };
			const fix reach = (fix)(((int64_t)std::abs(of(c.side, k)) + std::abs(of(c.up, k))) * c.half >> 16);
			const fix end = of(c.from, k) + (fix)((int64_t)of(c.way, k) * c.length >> 16);
			a[k] = std::max(terragen::floorInt(std::min(of(c.from, k), end) - reach), lo_s[k]);
			b[k] = std::min(terragen::floorInt(std::max(of(c.from, k), end) + reach) + 1, hi_s[k]);
		}
		// (per layer, only the rows near the beam's line at that height, widened as `a` and `b` are: a slanted one's
		// box is mostly rows it misses, and each was looked over)
		const double from_y = c.from.y, from_z = c.from.z, dy = (double)c.way.y * c.length / ONE, dz = (double)c.way.z * c.length / ONE;
		const double ry = ((double)std::abs(c.side.y) + std::abs(c.up.y)) * c.half / ONE + 2 * ONE,
				rz = ((double)std::abs(c.side.z) + std::abs(c.up.z)) * c.half / ONE + 2 * ONE;
		for (s32 y = a[1]; y < b[1]; y++) {
			const double at_y = (double)y * ONE + ONE / 2 - from_y;
			double t0 = 0, t1 = 1;
			if (std::fabs(dy) > 1) {
				t0 = std::max(t0, std::min((at_y - ry) / dy, (at_y + ry) / dy));
				t1 = std::min(t1, std::max((at_y - ry) / dy, (at_y + ry) / dy));
			} else if (std::fabs(at_y) > ry) {
				continue;
			}
			if (t1 < t0)
				continue;
			const double z_lo = from_z + std::min(t0 * dz, t1 * dz) - rz, z_hi = from_z + std::max(t0 * dz, t1 * dz) + rz;
			const s32 za = std::max(a[2], (s32)std::floor(z_lo / ONE) - 1), zb = std::min(b[2], (s32)std::ceil(z_hi / ONE) + 1);
			for (s32 z = za; z < zb; z++) {
				// (only the run of x the beam can reach along this row, widened past what rounding could move: its box is
				// mostly empty for a slanted one)
				const auto [x0, x1] = reach(bounds, y, z, a[0], b[0]);
				// whether a sixteenth's middle is in the beam: each test is monotone along the row (a dot product linear in
				// x, floored), so what's in it is one run; its ends are tried exactly, and it's filled a node's row at a
				// time (every sixteenth was tried, most of planting a chunk)
				const auto in = [&](s32 x) {
					const int64_t px = (int64_t)x * ONE + ONE / 2 - c.from.x, py = (int64_t)y * ONE + ONE / 2 - c.from.y,
							pz = (int64_t)z * ONE + ONE / 2 - c.from.z;
					const fix along = dot(px, py, pz, c.way);
					return along >= 0 && along <= c.length && std::abs(dot(px, py, pz, c.side)) <= c.half &&
							std::abs(dot(px, py, pz, c.up)) <= c.half;
				};
				s32 first = x0;
				while (first < x1 && !in(first))
					first++;
				if (first == x1)
					continue;
				s32 last = x1 - 1;
				while (!in(last))
					last--;
				const s32 ny = flooredDiv(y, STEPS), nz = flooredDiv(z, STEPS);
				for (s32 x = first; x <= last;) {
					const s32 nx = flooredDiv(x, STEPS);
					const s32 from = x - nx * STEPS, to = std::min(last - nx * STEPS, STEPS - 1);
					const v3s16 at(foot.X + nx, foot.Y + ny, foot.Z + nz);
					// (the last row's node, most often this one's: the map's lookup was most of a row's cost)
					const u64 key = keyOf(at);
					if (!last_node || key != last_key) {
						last_node = &nodes[key]; // (stable: an unordered_map's elements stay where they are)
						last_node->at = at;
						last_key = key;
					}
					CutNode &n = *last_node;
					u16 &row = n.rows[(y - ny * STEPS) * STEPS + (z - nz * STEPS)];
					const u16 run = (u16)(((1u << (to + 1)) - 1) & ~((1u << from) - 1));
					n.parts[(int)c.part] += (s32)std::bitset<STEPS>(run & ~row).count();
					row |= run;
					x = nx * STEPS + to + 1;
				}
			}
		}
	}
	// laid on the coarser grid: each cell of it whole where any of its wood is (2026-12-22: trees drawn at quarters)
	if (WOOD_GRAIN < STEPS)
		for (auto &[key, n] : nodes)
			coarsen(n);
	return nodes;
}

void coarsen(CutNode &n)
{
	constexpr s32 CELL = STEPS / WOOD_GRAIN;
	constexpr u16 ROW = (1u << CELL) - 1;
	for (s32 y0 = 0; y0 < STEPS; y0 += CELL)
		for (s32 z0 = 0; z0 < STEPS; z0 += CELL) {
			u16 any = 0; // the cells along x with wood in them, a bit each (their first sixteenth's)
			for (s32 y = y0; y < y0 + CELL; y++)
				for (s32 z = z0; z < z0 + CELL; z++)
					any |= n.rows[y * STEPS + z];
			u16 row = 0;
			for (s32 x0 = 0; x0 < STEPS; x0 += CELL)
				if (any & (ROW << x0))
					row |= (u16)(ROW << x0);
			for (s32 y = y0; y < y0 + CELL; y++)
				for (s32 z = z0; z < z0 + CELL; z++)
					n.rows[y * STEPS + z] = row;
		}
}

Reach reachOf(const Cut &c)
{
	const auto bound = [&](flora::V n, double least, double most) {
		// dot(x) = ((x * ONE + ONE / 2 - from.x) * n.x + py * n.y + pz * n.z) / ONE: k * x + m, m linear in (py, pz)
		return Reach::Bound{ (double)n.x, std::fabs((double)n.x) < 1 ? 0 : 1 / (double)n.x,
			((double)ONE / 2 - c.from.x) * n.x / ONE, (double)n.y / ONE, (double)n.z / ONE, least, most };
	};
	return { { bound(c.way, 0, c.length), bound(c.side, -c.half, c.half), bound(c.up, -c.half, c.half) },
		(double)ONE / 2 - c.from.y, (double)ONE / 2 - c.from.z };
}

// [x0, x1) narrowed to the sixteenths along row (y, z) the cut's tests can pass: each (along, across, up) is linear in x,
// so its bounds give a run; worked in doubles, then widened by MARGIN (what's tried is still tested exactly).
std::pair<s32, s32> reach(const Reach &r, s32 y, s32 z, s32 x0, s32 x1)
{
	constexpr double MARGIN = 2;
	double lo = x0, hi = x1;
	const double py = (double)y * ONE + r.py, pz = (double)z * ONE + r.pz;
	for (const Reach::Bound &b : r.bounds) {
		const double m = b.m + py * b.y + pz * b.z;
		if (b.inverse == 0) {
			if (m < b.least - 2 * ONE || m > b.most + 2 * ONE)
				return { x0, x0 }; // (flat along the row, and well outside: none)
			continue;
		}
		double a = (b.least - m) * b.inverse, e = (b.most - m) * b.inverse;
		if (a > e)
			std::swap(a, e);
		lo = std::max(lo, std::floor(a) - MARGIN);
		hi = std::min(hi, std::ceil(e) + 1 + MARGIN);
	}
	if (hi <= lo)
		return { x0, x0 };
	return { (s32)lo, (s32)hi };
}

} // namespace

std::vector<v3s16> woodNodes(const flora::Grown &plant, int turn, bool mirror)
{
	const s16 far = (s16)(flora::MOST_REACH + 8);
	std::vector<v3s16> out;
	for (const auto &[key, n] : cut(plant, v3s16(0, 0, 0), turn, mirror, 0, v3s16(-far, -far, -far), v3s16(far, (s16)(far * 8), far)))
		out.push_back(n.at);
	return out;
}

std::vector<Stood> stoodBeams(const flora::Grown &plant, const sprig::Sprig &pose)
{
	std::vector<Stood> out;
	const auto real = [](const flora::V &v) { return v3f((float)v.x / ONE, (float)v.y / ONE, (float)v.z / ONE); };
	for (const flora::Beam &beam : flora::beams(plant.graph)) {
		const Cut c = cutOf(beam, plant.graph.grain, pose.turn(), pose.mirror(), pose.rise());
		const v3f from = real(c.from);
		out.push_back({ from, from + real(c.way) * ((float)c.length / ONE), (float)c.half / ONE, flora::solid(beam, plant.graph.grain) });
	}
	return out;
}

std::map<v3s16, shape::Shape> woodShapes(const flora::Grown &plant, v3s16 foot, const sprig::Sprig &pose)
{
	const s16 far = (s16)(flora::MOST_REACH + 8);
	std::map<v3s16, shape::Shape> out;
	for (const auto &[key, n] : cut(plant, foot, pose.turn(), pose.mirror(), pose.rise(), foot - v3s16(far, far, far),
				 foot + v3s16(far, (s16)(far * 8), far))) {
		shape::Shape s;
		for (s32 y = 0; y < STEPS; y++)
			for (s32 z = 0; z < STEPS; z++)
				s.setRow(y, z, n.rows[y * STEPS + z]);
		out[n.at] = s;
	}
	return out;
}

void place(const flora::Grown &plant, const flora::Colours &colours, v3s16 foot, const sprig::Sprig &pose, v3s16 lo, v3s16 hi,
		const PlantBlocks &blocks, MMVManip &vm, const Open &open, std::map<v3s16, shape::Shape> &shapes)
{
	const std::unordered_map<u64, CutNode> nodes = cut(plant, foot, pose.turn(), pose.mirror(), pose.rise(), lo, hi);
	// (its parts' colours' nearest in the palette, each found once: a search of all 256)
	std::array<u8, (int)flora::Part::Count> colour_of{};
	for (int p = 0; p < (int)flora::Part::Count; p++)
		colour_of[p] = paletteIndex(flora::colourOf((flora::Part)p, colours));
	for (const auto &[key, n] : nodes) {
		const v3s16 at = n.at;
		// (wood takes a node from another tree's leaves: terra_leaves.h)
		if (at.X < lo.X || at.X > hi.X || at.Y < lo.Y || at.Y > hi.Y || at.Z < lo.Z || at.Z > hi.Z || !vm.m_area.contains(at) ||
				(!open(at) && vm.getNodeNoExNoEmerge(at).getContent() != blocks.leaf))
			continue;
		int part = 0;
		for (int p = 1; p < (int)flora::Part::Count; p++)
			if (n.parts[p] * flora::PARTS[p].weight > n.parts[part] * flora::PARTS[part].weight)
				part = p;
		const flora::Part chosen = (flora::Part)part;
		const u8 colour = colour_of[(int)chosen];
		vm.setNodeNoEmerge(at, MapNode(blocks.of(chosen), 0, colour));
		bool whole = true;
		for (const u16 r : n.rows)
			whole = whole && r == FULL;
		if (whole) {
			shapes.erase(at);
			continue;
		}
		shape::Shape out;
		for (s32 y = 0; y < STEPS; y++)
			for (s32 z = 0; z < STEPS; z++)
				out.setRow(y, z, n.rows[y * STEPS + z]);
		shapes[at] = out;
	}
	placeLeaves(plant, colours, foot, pose, lo, hi, blocks, vm, open, shapes);
}

} // namespace terra
