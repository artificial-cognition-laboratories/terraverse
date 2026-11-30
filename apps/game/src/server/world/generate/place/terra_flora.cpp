// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/world/generate/place/terra_flora.h"
#include "src/shared/base/exceptions.h"
#include "src/shared/map/map.h"
#include "src/shared/game/content/nodedef.h"
#include <algorithm>
#include <array>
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

std::pair<s32, s32> reach(const Cut &c, s32 y, s32 z, s32 x0, s32 x1);

// The nodes a plant's wood fills, stood at `foot` as `pose` says: only the part between `lo` and `hi` (nodes).
std::unordered_map<u64, CutNode> cut(const flora::Grown &plant, v3s16 foot, int turn, bool mirror, int rise, v3s16 lo, v3s16 hi)
{
	std::unordered_map<u64, CutNode> nodes;
	const auto keyOf = [](v3s16 p) { return ((u64)(u16)p.X << 32) | ((u64)(u16)p.Y << 16) | (u64)(u16)p.Z; };
	// the area's nodes, in sixteenths from the foot node's corner: what's outside is never written
	const s32 lo_s[3] = { (lo.X - foot.X) * STEPS, (lo.Y - foot.Y) * STEPS, (lo.Z - foot.Z) * STEPS };
	const s32 hi_s[3] = { (hi.X - foot.X + 1) * STEPS, (hi.Y - foot.Y + 1) * STEPS, (hi.Z - foot.Z + 1) * STEPS };
	for (const flora::Beam &beam : plant.wood) {
		const Cut c = cutOf(beam, plant.graph.grain, turn, mirror, rise);
		// its box, the chunk's part of it
		s32 a[3], b[3];
		for (int k = 0; k < 3; k++) {
			const auto of = [](flora::V v, int k) { return k == 0 ? v.x : k == 1 ? v.y : v.z; };
			const fix reach = (fix)(((int64_t)std::abs(of(c.side, k)) + std::abs(of(c.up, k))) * c.half >> 16);
			const fix end = of(c.from, k) + (fix)((int64_t)of(c.way, k) * c.length >> 16);
			a[k] = std::max(terragen::floorInt(std::min(of(c.from, k), end) - reach), lo_s[k]);
			b[k] = std::min(terragen::floorInt(std::max(of(c.from, k), end) + reach) + 1, hi_s[k]);
		}
		for (s32 y = a[1]; y < b[1]; y++)
			for (s32 z = a[2]; z < b[2]; z++) {
				// (only the run of x the beam can reach along this row: its box is mostly empty for a slanted one, and every
				// sixteenth of it was tried, most of a far tile's tree; each is still tried exactly, the run widened past
				// what rounding could move, so what's cut is as before)
				const auto [x0, x1] = reach(c, y, z, a[0], b[0]);
				// (the node a run's in, looked up once a node: up to 16 sixteenths of a row are one)
				CutNode *node = nullptr;
				s32 node_x = S32_MIN;
				for (s32 x = x0; x < x1; x++) {
					// a sixteenth's middle, from the beam's start
					const int64_t px = (int64_t)x * ONE + ONE / 2 - c.from.x, py = (int64_t)y * ONE + ONE / 2 - c.from.y,
							pz = (int64_t)z * ONE + ONE / 2 - c.from.z;
					const fix along = dot(px, py, pz, c.way);
					if (along < 0 || along > c.length || std::abs(dot(px, py, pz, c.side)) > c.half || std::abs(dot(px, py, pz, c.up)) > c.half)
						continue;
					const s32 nx = flooredDiv(x, STEPS), ny = flooredDiv(y, STEPS), nz = flooredDiv(z, STEPS);
					if (!node || nx != node_x) {
						const v3s16 at(foot.X + nx, foot.Y + ny, foot.Z + nz);
						node = &nodes[keyOf(at)]; // (stable: an unordered_map's elements stay where they are)
						node->at = at;
						node_x = nx;
					}
					CutNode &n = *node;
					u16 &row = n.rows[(y - ny * STEPS) * STEPS + (z - nz * STEPS)];
					const u16 bit = (u16)(1u << (x - nx * STEPS));
					if (!(row & bit)) {
						row |= bit;
						n.parts[(int)c.part]++;
					}
				}
			}
	}
	return nodes;
}

// [x0, x1) narrowed to the sixteenths along row (y, z) the cut's tests can pass: each (along, across, up) is linear in x,
// so its bounds give a run; worked in doubles, then widened by MARGIN (what's tried is still tested exactly).
std::pair<s32, s32> reach(const Cut &c, s32 y, s32 z, s32 x0, s32 x1)
{
	constexpr double MARGIN = 2;
	double lo = x0, hi = x1;
	const double py = (double)y * ONE + ONE / 2 - c.from.y, pz = (double)z * ONE + ONE / 2 - c.from.z;
	const auto bound = [&](flora::V n, double least, double most) {
		// dot(x) = ((x * ONE + ONE / 2 - from.x) * n.x + py * n.y + pz * n.z) / ONE: k * x + m, in fix
		const double k = (double)n.x, m = (((double)ONE / 2 - c.from.x) * n.x + py * n.y + pz * n.z) / ONE;
		if (std::fabs(k) < 1) {
			if (m < least - 2 * ONE || m > most + 2 * ONE)
				hi = lo; // (flat along the row, and well outside: none)
			return;
		}
		double a = (least - m) / k, b = (most - m) / k;
		if (a > b)
			std::swap(a, b);
		lo = std::max(lo, std::floor(a) - MARGIN);
		hi = std::min(hi, std::ceil(b) + 1 + MARGIN);
	};
	bound(c.way, 0, c.length);
	bound(c.side, -c.half, c.half);
	bound(c.up, -c.half, c.half);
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
		if (at.X < lo.X || at.X > hi.X || at.Y < lo.Y || at.Y > hi.Y || at.Z < lo.Z || at.Z > hi.Z || !vm.m_area.contains(at) ||
				!open(at))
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
}

} // namespace terra
