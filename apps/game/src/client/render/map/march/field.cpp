// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/map/march/field.h"
#include <array>
#include "src/client/render/map/mesh/mapblock_mesh.h"
#include "src/client/render/map/mesh/coarsen.h"
#include "src/client/render/textures/tile.h"
#include "src/engine/runtime/sim/ground/ground.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"
#include "library/platform/trace/trace.h"
#include <algorithm>

namespace march {

namespace {
constexpr int N = MAP_BLOCKSIZE;
int nodeIndex(v3s16 p) { return (p.Z * N + p.Y) * N + p.X; }
} // namespace

std::optional<Field> Builder::build()
{
	const std::optional<core::matrix4> placed = place();
	if (!placed) {
		trace::count("Ground march: blocks not held, a seam's [#]", 1, trace::Fold::Sum);
		return std::nullopt;
	}
	Field field;
	field.place = *placed;
	field.heights.assign((size_t)ATLAS_W * ATLAS_H * 2, 0);
	field.looks.assign((size_t)ATLAS_W * ATLAS_H * 4, 0);
	field.light.assign((size_t)N * N, video::SColor(0));
	field.taken.assign((size_t)N * N * N, false);
	const v3s16 base = o.data.m_blockpos * MAP_BLOCKSIZE;
	// a column of level k's texel
	const auto texel = [](int k, int cx, int cz) { return (size_t)(LEVEL_AT[k][1] + cz) * ATLAS_W + LEVEL_AT[k][0] + cx; };
	// each level's columns' node (its top's), for the sides' foot; the finest's, for which nodes are free
	std::vector<s16> node_of((size_t)ATLAS_W * ATLAS_H, -1);
	bool any = false;
	for (s16 z = 0; z < N; z++)
		for (s16 x = 0; x < N; x++)
			for (s16 y = N - 1; y >= 0; y--) {
				const v3s16 rel(x, y, z);
				if (!o.data.m_hidden.empty() && o.data.m_hidden[nodeIndex(rel)])
					continue;
				const ground::Top *top = o.top(base + rel);
				if (!top)
					continue;
				// held only whole: every column of its surface free (none held by a node over it)
				bool free = true;
				for (int i = 0; i < STEPS && free; i++)
					for (int j = 0; j < STEPS && free; j++)
						free = !top->surface[i][j] || node_of[texel(0, x * STEPS + i, z * STEPS + j)] < 0;
				u16 top_layer = 0, side_layer = 0;
				if (!free) {
					trace::count("Ground march: nodes meshed, under another's top [#]", 1, trace::Fold::Sum);
					continue;
				}
				if (!tiles(rel, field, top_layer, side_layer)) {
					trace::count("Ground march: nodes meshed, their tiles [#]", 1, trace::Fold::Sum);
					continue;
				}
				field.taken[nodeIndex(rel)] = true;
				field.light[(size_t)z * N + x] = o.light(base + rel, top->below);
				// every level's columns (the mesher's coarsen, made from the finer level's sums)
				detail::eachLevel(*top, LEVELS, [&](int k, int i, int j, int h) {
					const int per = STEPS >> k;
					const size_t c = texel(k, x * per + i, z * per + j);
					if (node_of[c] >= 0)
						return; // (a coarse one a higher node's held already: the highest's)
					field.heights[2 * c] = (u16)(y * STEPS + h + 1);
					field.looks[4 * c] = (u8)top_layer;
					field.looks[4 * c + 1] = (u8)(top_layer >> 8);
					field.looks[4 * c + 2] = (u8)side_layer;
					field.looks[4 * c + 3] = (u8)(side_layer >> 8);
					node_of[c] = y;
					any = true;
				});
			}
	if (!any)
		return std::nullopt;
	trace::count("Ground march: blocks held [#]", 1, trace::Fold::Sum);
	// each side goes down to the lowest of the columns beside it, no lower than its own node's floor (under it is the
	// node below, meshed); at the block's edge, to its node's floor (the block beside draws its own)
	int lowest = HIGHEST, highest = 0;
	std::array<int, PARTS * PARTS> part_low, part_high; // the same, each part's
	part_low.fill(HIGHEST);
	part_high.fill(-1);
	std::vector<u16> own_foot((size_t)ATLAS_W * ATLAS_H, 0); // each column's own foot, before the coarser ones'
	for (int k = 0; k < LEVELS; k++) {
		const int W = SIDE >> k;
		const auto heightAt = [&](int cx, int cz) -> int {
			if (cx < 0 || cz < 0 || cx >= W || cz >= W)
				return -1;
			return (int)field.heights[2 * texel(k, cx, cz)] - 1;
		};
		for (int cz = 0; cz < W; cz++)
			for (int cx = 0; cx < W; cx++) {
				const int h = heightAt(cx, cz);
				if (h < 0)
					continue;
				const int floor = node_of[texel(k, cx, cz)] * STEPS;
				int foot = h;
				for (const auto &[dx, dz] : { std::pair{ 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }) {
					const int beside = heightAt(cx + dx, cz + dz);
					foot = std::min(foot, beside < 0 ? floor : beside);
				}
				field.heights[2 * texel(k, cx, cz) + 1] = (u16)std::max(foot, floor);
				own_foot[texel(k, cx, cz)] = (u16)std::max(foot, floor);
				lowest = std::min(lowest, std::max(foot, floor));
				highest = std::max(highest, h);
				const int part = ((cz << k) / PART) * PARTS + (cx << k) / PART;
				part_low[part] = std::min(part_low[part], std::max(foot, floor));
				part_high[part] = std::max(part_high[part], h);
			}
	}
	// each column's foot as low as any coarser level's column over it that holds ground (their own feet, as kept)
	for (int k = 0; k < LEVELS - 1; k++)
		for (int cz = 0; cz < (SIDE >> k); cz++)
			for (int cx = 0; cx < (SIDE >> k); cx++) {
				const size_t own = 2 * texel(k, cx, cz);
				if (field.heights[own] == 0)
					continue;
				u16 foot = field.heights[own + 1];
				for (int j = k + 1; j < LEVELS; j++) {
					const size_t up = 2 * texel(j, cx >> (j - k), cz >> (j - k));
					if (field.heights[up] != 0)
						foot = std::min(foot, own_foot[up / 2]);
				}
				field.heights[own + 1] = foot;
			}
	// each node's highest top, every level's: a ray over it has nothing in it to meet (a level's columns slide only
	// toward the next coarser's, in the same node)
	for (int nz = 0; nz < MAP_BLOCKSIZE; nz++)
		for (int nx = 0; nx < MAP_BLOCKSIZE; nx++) {
			u16 most = 0;
			for (int k = 0; k < LEVELS; k++) {
				const int per = STEPS >> k;
				for (int j = 0; j < per; j++)
					for (int i = 0; i < per; i++)
						most = std::max(most, field.heights[2 * texel(k, nx * per + i, nz * per + j)]);
			}
			field.heights[2 * ((size_t)(NODE_MOST_AT[1] + nz) * ATLAS_W + NODE_MOST_AT[0] + nx)] = most;
		}
	// over bigger squares: each the highest of the four under it
	for (int l = 0; l < MOST_LEVELS; l++) {
		const int n = MAP_BLOCKSIZE >> (l + 1);
		const auto below = [&](int x, int z) {
			return l == 0 ? field.heights[2 * ((size_t)(NODE_MOST_AT[1] + z) * ATLAS_W + NODE_MOST_AT[0] + x)]
			              : field.heights[2 * ((size_t)(MOST_AT[l - 1][1] + z) * ATLAS_W + MOST_AT[l - 1][0] + x)];
		};
		for (int z = 0; z < n; z++)
			for (int x = 0; x < n; x++)
				field.heights[2 * ((size_t)(MOST_AT[l][1] + z) * ATLAS_W + MOST_AT[l][0] + x)] = std::max(
						std::max(below(2 * x, 2 * z), below(2 * x + 1, 2 * z)), std::max(below(2 * x, 2 * z + 1), below(2 * x + 1, 2 * z + 1)));
	}
	for (int z = 0; z < MEAN_W; z++)
		for (int x = 0; x < MEAN_W; x++)
			if (const std::optional<float> mean = meanTop(x - MEAN_RING, z - MEAN_RING))
				field.heights[2 * ((size_t)(MEAN_AT[1] + z) * ATLAS_W + MEAN_AT[0] + x)] =
						(u16)std::clamp(std::lround((*mean + MEAN_UNDER) * MEAN_STEPS) + 1, 1L, 65535L);
	field.low = (u16)lowest;
	field.high = (u16)std::min(highest + 1, HIGHEST); // (a top's met at its height: just over it)
	for (int p = 0; p < PARTS * PARTS; p++)
		field.parts[p] = part_high[p] < 0 ? std::array<u16, 2>{ 0, 0 } // (no ground: a box of no height, never drawn on)
		                                  : std::array<u16, 2>{ (u16)part_low[p], (u16)std::min(part_high[p] + 1, HIGHEST) };
	return field;
}

// The tiles a node's ground wears, as layers of the field's array texture: false if they can't be (not an array's
// layer, another array's, an overlay, coloured, animated, scaled to the world): its ground's meshed
bool Builder::tiles(v3s16 rel, Field &field, u16 &top, u16 &side) const
{
	const MapNode n = o.data.m_vmanip.getNodeNoExNoEmerge(o.data.m_blockpos * MAP_BLOCKSIZE + rel);
	TileSpec specs[2];
	getNodeTile(n, rel, v3s16(0, 1, 0), &o.data, specs[0]);
	getNodeTile(n, rel, v3s16(1, 0, 0), &o.data, specs[1]);
	u16 layers[2];
	for (int k = 0; k < 2; k++) {
		const TileLayer &l = specs[k].layers[0];
		if (!l.texture || l.texture->getType() != video::ETT_2D_ARRAY || specs[k].layers[1].texture ||
				(l.material_flags & MATERIAL_FLAG_ANIMATION) || l.scale != 1 ||
				(l.has_color && l.color != video::SColor(0xFFFFFFFF)))
			return false;
		if (field.tiles && field.tiles != l.texture)
			return false;
		field.tiles = l.texture;
		layers[k] = l.texture_layer_idx;
	}
	top = layers[0];
	side = layers[1];
	return true;
}

// Where the block's flat space goes: as its mesh is (off a planet, as it's stored; on one, its chart's, read off four
// points: within a block the chart bends a node by millionths). None for a seam's block (bent exactly, and cut to its
// grid's territory: meshed).
std::optional<core::matrix4> Builder::place() const
{
	core::matrix4 m;
	if (o.data.m_mesh_grid.cell_size != 1)
		return std::nullopt; // (meshes of several blocks: not held)
	const planet::Atlas *atlas = o.data.m_atlas;
	if (!atlas)
		return m;
	const v3s16 bp = o.data.m_blockpos;
	const auto chart = atlas->blockChart({ bp.X, bp.Y, bp.Z });
	if (!chart)
		return m;
	if (!atlas->interior({ bp.X, bp.Y, bp.Z }))
		return std::nullopt;
	const v3s16 low = bp * MAP_BLOCKSIZE;
	const auto at = [&](double x, double y, double z) {
		const auto p = atlas->onPlanet(*chart, low.X + x, low.Y + y, low.Z + z);
		return v3f(p.x, p.y, p.z);
	};
	const v3f o0 = at(0, 0, 0), ex = at(1, 0, 0) - o0, ey = at(0, 1, 0) - o0, ez = at(0, 0, 1) - o0;
	// columns: each flat axis (a node, BS) where it goes; the origin (node 0's middle) at its place, BS
	f32 *v = m.pointer();
	v[0] = ex.X; v[1] = ex.Y; v[2] = ex.Z; v[3] = 0;
	v[4] = ey.X; v[5] = ey.Y; v[6] = ey.Z; v[7] = 0;
	v[8] = ez.X; v[9] = ez.Y; v[10] = ez.Z; v[11] = 0;
	v[12] = o0.X * BS; v[13] = o0.Y * BS; v[14] = o0.Z * BS; v[15] = 1;
	return m;
}

std::optional<float> Builder::meanTop(s16 x, s16 z) const
{
	const v3s16 base = o.data.m_blockpos * MAP_BLOCKSIZE;
	for (s16 y = N - 1; y >= 0; y--) {
		const ground::Top *top = o.top(base + v3s16(x, y, z));
		if (!top)
			continue;
		int sum = 0, held = 0;
		for (int i = 0; i < STEPS; i++)
			for (int j = 0; j < STEPS; j++)
				if (top->surface[i][j]) {
					sum += top->cells[i][j];
					held++;
				}
		if (held)
			return y * STEPS + (float)sum / held;
	}
	return std::nullopt;
}

} // namespace march
