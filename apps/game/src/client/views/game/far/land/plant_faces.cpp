// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/land/faces.h"
#include "src/client/views/game/far/land/plant_merge.h"
#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>

namespace far::faces {

namespace {
// a plant voxel's key in a tile's set of them: its cell (−2..TILE + 1, the border's and one past, for what's beside
// and over them) and its height
int64_t voxelKey(s32 i, s32 j, s32 y)
{
	return ((int64_t)(i + 2) * (TILE + 4) + (j + 2)) * ((int64_t)1 << 32) + (int64_t)(u32)y;
}
constexpr float SHADE = 0.12f; // how much lighter or darker a crown's voxel may be
float shade(const TileKey &key, const PlantVoxel &v);

// How much sky a plant face's corner sees past the plants over it, as flora's shade lights the near view's crowns
// (library/universe/worlds/gen/flora/floragen/src/derive/shade.cpp, its tuning): the plants' depth over the cell in front of it, OVER blocks up,
// in a spread of columns, light lost by e^−THROUGH a block of it, never darker than DARKEST
constexpr float OVER = 2.0f, THROUGH = 1.2f, DARKEST = 0.35f;
struct Shade
{
	const std::unordered_set<int64_t> &taken;
	s32 cell;

	// at a corner (blocks, as the face's) of voxel v's face f, v's low corner at (x0, y0, z0)
	float at(const PlantVoxel &v, Face f, const v3f &corner, float x0, float y0, float z0) const
	{
		const v3f n = NORMAL[f];
		const v3f middle(x0 + cell * 0.5f, y0 + cell * 0.5f, z0 + cell * 0.5f);
		// the cell in front of the face at this corner: half a cell out, a quarter in from the corner
		const v3f in = middle - corner;
		const auto nudge = [&](float d) { return d > 0 ? 0.25f : d < 0 ? -0.25f : 0.f; };
		const v3f front = corner + n * (0.5f * cell) + v3f(nudge(in.X), nudge(in.Y), nudge(in.Z)) * (float)cell;
		const s32 i = (s32)std::floor((front.X - x0) / cell) + v.i, j = (s32)std::floor((front.Z - z0) / cell) + v.j;
		const s32 y = v.y + (s32)std::floor((front.Y - y0) / cell) * cell;
		const s32 up = std::max<s32>(1, (s32)std::lround(OVER / cell));
		// (each voxel over it as deep as it is, but no deeper than OVER all told: a coarse cell over a face counted
		// whole, four blocks of it and more, every crown's sides went their darkest, far darker than near, sprint 178)
		const float each = std::min((float)cell, OVER) / 9;
		float depth = 0;
		for (s32 dj = -1; dj <= 1; dj++)
			for (s32 di = -1; di <= 1; di++)
				for (s32 k = 1; k <= up; k++)
					depth += taken.count(voxelKey(i + di, j + dj, y + k * cell)) ? each : 0.f;
		return std::max(DARKEST, std::exp(-THROUGH * depth));
	}
};
// A crown lit as the rounded mass it is from afar, not its cubes (sprint 178): each corner's way the plant's own
// voxels round it lie from, within ROUND cells, a little of its face's own way kept so its edges still read
constexpr s32 ROUND = 2;
constexpr float FACE_KEPT = 0.3f;
// flat up to cells this size (blocks), wholly rounded from this; a flat crown's voxels shaded this share of SHADE
// how much each voxel touching a face's corner in front of it darkens it (three: its darkest)
constexpr float CREASE = 0.14f;
constexpr float FLAT_UPTO = 2, ROUNDED_FROM = 8, FLAT_SHADE = 0.35f;
struct Round
{
	const std::unordered_set<int64_t> &taken;
	s32 cell;
	mutable std::unordered_map<int64_t, v3f> made; // by lattice point: a corner's shared by the faces round it

	// at lattice point (i, j, y): i, j a corner's cell edges, y in blocks (a multiple of cell from the voxels')
	v3f at(s32 i, s32 j, s32 y) const
	{
		const int64_t key = voxelKey(i, j, y);
		const auto found = made.find(key);
		if (found != made.end())
			return found->second;
		v3f away;
		// each voxel round it: its middle at (i + di + ½, j + dj + ½, y + (dy + ½) · cell), pushing the corner off
		for (s32 dy = -ROUND; dy < ROUND; dy++)
			for (s32 dj = -ROUND; dj < ROUND; dj++)
				for (s32 di = -ROUND; di < ROUND; di++)
					if (taken.count(voxelKey(i + di, j + dj, y + dy * cell)))
						away -= v3f(di + 0.5f, dy + 0.5f, dj + 0.5f);
		if (away.getLengthSQ() > 1e-6f)
			away.normalize();
		return made[key] = away;
	}
};
} // namespace

void plants(Builder &b, const Tile &tile, const Palette &palette, Shading shading)
{
	const s32 cell = tile.key.cell();
	std::unordered_set<int64_t> taken;
	for (const PlantVoxel &v : tile.plants)
		taken.insert(voxelKey(v.i, v.j, v.y));
	b.plant = true;
	const Round round{ taken, cell, {} };
	// How rounded a crown's lit, by its voxels' size (2026-12-23): at the finest levels a voxel's near size, lit by its
	// own faces as the near view's are, so its corners read; rounded into a mass only where a crown's a few voxels
	// (cells of ROUNDED_FROM blocks and more), eased between. Its voxels' own shades as much less where it's flat: a
	// face's whole shade, ±SHADE, was louder than the light on its faces, and the crowns read as speckle, not boxes
	const float rounded = std::clamp((std::log2((float)cell) - std::log2(FLAT_UPTO)) /
			(std::log2(ROUNDED_FROM) - std::log2(FLAT_UPTO)), 0.f, 1.f);
	const float voxel_shade = shading == Shading::Baked ? SHADE * (FLAT_SHADE + (1 - FLAT_SHADE) * rounded) : 0.f;
	// faces lit flat (only where a crown's not rounded) gathered to be merged: the shader shades each voxel
	PlantMerge merge;
	const bool merging = shading == Shading::Shader && rounded <= 0;
	for (const PlantVoxel &v : tile.plants) {
		if (v.i < 0 || v.i >= TILE || v.j < 0 || v.j >= TILE)
			continue; // (the border's: only for its faces' neighbours)
		b.quarter = (u8)((v.i >= TILE / 2) | (v.j >= TILE / 2) << 1);
		b.cell_at = v.j * TILE + v.i;
		b.plant_floor = (float)tile.at(v.i, v.j).ground + 0.5f; // (a voxel on it: v.y = ground + 1, its y0 this)
		const float x0 = (float)(v.i * cell) - 0.5f, x1 = x0 + (float)cell, z0 = (float)(v.j * cell) - 0.5f, z1 = z0 + (float)cell;
		const float y0 = (float)v.y - 0.5f, y1 = y0 + (float)cell;
		// (a crown's as its outside is, young at its tips, as the near view paints it: flora's paint)
		video::SColorf colour = rgb(v.of == PlantVoxel::Of::Crown ? flora::mesh::paint::outside(v.colour) : v.colour);
		if (v.of == PlantVoxel::Of::Crown) { // each voxel of a crown its own shade, as a near crown's leaves vary
			const float k = 1 + voxel_shade * shade(tile.key, v);
			colour = video::SColorf(colour.r * k, colour.g * k, colour.b * k, 1);
		}
		// each face's corners darkened by the plants over them, as the near view's crowns are (flora's shade)
		const Shade sky{ taken, cell };
		// a face's corner darkened by the voxels in front of it there, its two edges' and the one between (2026-12-23):
		// each step of a crown a dark crease, as the near view's show by its finer voxels and the shadow map, so its
		// boxes read. Only where a crown's lit flat: a rounded one's a mass, not boxes
		const auto creased = [&](const PlantVoxel &at, Face f, const v3f &corner, float ax, float ay, float az) {
			const v3f n = NORMAL[f];
			const v3f middle(ax + cell * 0.5f, ay + cell * 0.5f, az + cell * 0.5f);
			const auto way = [](float d, float normal) { return normal != 0 ? 0 : d > 0 ? 1 : -1; };
			const s32 di = way(corner.X - middle.X, n.X), dy = way(corner.Y - middle.Y, n.Y), dj = way(corner.Z - middle.Z, n.Z);
			const s32 fi = at.i + (s32)n.X, fj = at.j + (s32)n.Z, fy = at.y + (s32)n.Y * cell;
			// the two along its edges: the tangent ways one at a time
			s32 edges[2][3], e = 0;
			if (di) { edges[e][0] = di; edges[e][1] = 0; edges[e][2] = 0; e++; }
			if (dy) { edges[e][0] = 0; edges[e][1] = dy; edges[e][2] = 0; e++; }
			if (dj && e < 2) { edges[e][0] = 0; edges[e][1] = 0; edges[e][2] = dj; e++; }
			const auto has = [&](s32 a, s32 y, s32 c) { return taken.count(voxelKey(fi + a, fj + c, fy + y * cell)) > 0; };
			const bool s1 = has(edges[0][0], edges[0][1], edges[0][2]), s2 = has(edges[1][0], edges[1][1], edges[1][2]);
			const bool across = has(edges[0][0] + edges[1][0], edges[0][1] + edges[1][1], edges[0][2] + edges[1][2]);
			const int shut = s1 && s2 ? 3 : (int)s1 + (int)s2 + (int)across;
			return 1 - CREASE * (float)shut;
		};
		static const s32 DI[4] = { 1, -1, 0, 0 }, DJ[4] = { 0, 0, 1, -1 };
		static const Face SIDE[4] = { EAST, WEST, NORTH, SOUTH };
		const auto face = [&](Face f, const v3f (&corner)[4]) {
			float lit[4];
			v3f normals[4];
			for (int k = 0; k < 4; k++) {
				lit[k] = sky.at(v, f, corner[k], x0, y0, z0) * (1 - (1 - creased(v, f, corner[k], x0, y0, z0)) * (1 - rounded));
				// (the corner's lattice point: its cell edges, its height in blocks)
				const s32 i = v.i + (corner[k].X > x0 + 0.5f * cell), j = v.j + (corner[k].Z > z0 + 0.5f * cell);
				const s32 y = v.y + (corner[k].Y > y0 + 0.5f * cell ? cell : 0);
				v3f n = NORMAL[f] * (1 + (FACE_KEPT - 1) * rounded) + round.at(i, j, y) * rounded;
				if (n.getLengthSQ() < 1e-6f || n.dotProduct(NORMAL[f]) < 0)
					n = NORMAL[f]; // (rounded to face into the crown, a hollow: its face's own way)
				normals[k] = n.normalize();
			}
			// (lit alike at every corner, its normals its face's: one of a merge's)
			if (merging && std::all_of(lit + 1, lit + 4, [&](float l) { return std::abs(l - lit[0]) < 1.f / 512; })) {
				merge.add({ .f = f, .i = v.i, .j = v.j, .y = v.y, .quarter = b.quarter, .cell_at = b.cell_at,
					.floor = b.plant_floor, .colour = colour, .lit = lit[0] });
				return;
			}
			b.quad(corner, lit, colour, normals);
		};
		if (!taken.count(voxelKey(v.i, v.j, v.y + cell)))
			face(UP, { { x0, y1, z0 }, { x0, y1, z1 }, { x1, y1, z1 }, { x1, y1, z0 } });
		if (!taken.count(voxelKey(v.i, v.j, v.y - cell)))
			face(DOWN, { { x0, y0, z0 }, { x1, y0, z0 }, { x1, y0, z1 }, { x0, y0, z1 } });
		for (int k = 0; k < 4; k++)
			if (!taken.count(voxelKey(v.i + DI[k], v.j + DJ[k], v.y)))
				switch (SIDE[k]) { // (as Builder::side winds them: bottom, top, top, bottom)
				case EAST:  face(EAST, { { x1, y0, z0 }, { x1, y1, z0 }, { x1, y1, z1 }, { x1, y0, z1 } }); break;
				case WEST:  face(WEST, { { x0, y0, z1 }, { x0, y1, z1 }, { x0, y1, z0 }, { x0, y0, z0 } }); break;
				case NORTH: face(NORTH, { { x1, y0, z1 }, { x1, y1, z1 }, { x0, y1, z1 }, { x0, y0, z1 } }); break;
				default:    face(SOUTH, { { x0, y0, z0 }, { x0, y1, z0 }, { x1, y1, z0 }, { x1, y0, z0 } }); break;
				}
	}
	merge.emit(b, cell);
	b.plant = false;
	b.cell_at = -1;
}

namespace {

// −1..1, the same for a voxel at every build of its tile (its place on its level's grid)
float shade(const TileKey &key, const PlantVoxel &v)
{
	u32 h = (u32)((s64)key.x * TILE + v.i) * 0x8da6b343u ^ (u32)((s64)key.z * TILE + v.j) * 0xd8163841u ^
			(u32)v.y * 0xcb1ab31fu ^ (u32)key.level * 0x9e3779b9u;
	h ^= h >> 15;
	h *= 0x2c1b3c6du;
	h ^= h >> 12;
	return (float)(h & 0xffff) / 32767.5f - 1;
}

} // namespace

} // namespace far::faces
