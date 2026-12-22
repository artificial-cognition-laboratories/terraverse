// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/land/relief.h"
#include "src/client/views/game/far/land/mesh.h"
#include "src/client/views/game/far/land/faces.h"
#include "src/client/views/game/far/bake/palette.h"
#include "src/engine/runtime/sim/ground/ground.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace far {

// a cell's values, as the levels are made of them
namespace cells {

struct Texel
{
	float height = Relief::NO;
	bool wet = false;
	float deep = 0; // a wet one's: its water over its ground, blocks
	video::SColorf top, side;
};

Texel finest(const Tile &tile, const Palette &palette, s32 i, s32 j);
float topOf(const Tile &tile, s32 i, s32 j);
float surface(const Tile &tile, s32 i, s32 j);
float corner(const Tile &tile, s32 i, s32 j);
Texel merged(const Texel *four, float voxel);
float rounded(float height, float voxel);
u32 packed(const video::SColorf &c);

} // namespace cells

Relief relief(const Tile &tile, const Palette &palette)
{
	Relief r;
	r.key = tile.key;
	r.heights.assign((size_t)Relief::WIDE * Relief::HIGH, Relief::NO);
	r.tops.assign(r.heights.size(), 0);
	r.sides.assign(r.heights.size(), 0);
	r.deep.assign(r.heights.size(), Relief::DRY);
	r.low = std::numeric_limits<float>::max();
	r.high = std::numeric_limits<float>::lowest();
	std::vector<cells::Texel> level((size_t)TILE * TILE), coarser;
	r.blocks.assign((size_t)TILE * TILE, CONTENT_IGNORE);
	r.plants = paintedPlants(tile);
	for (s32 j = 0; j < TILE; j++)
		for (s32 i = 0; i < TILE; i++) {
			level[(size_t)j * TILE + i] = cells::finest(tile, palette, i, j);
			const Cell &c = tile.at(i, j);
			if (!c.space)
				r.blocks[(size_t)j * TILE + i] = (c.water > c.ground ? c.liquid : c.top).getContent();
		}
	const float cell = (float)tile.key.cell();
	for (int k = 0; k < Relief::LEVELS; k++) {
		const s32 n = TILE >> k;
		if (k > 0) {
			// each a merge of the four under it, its voxel twice theirs
			coarser.assign((size_t)n * n, cells::Texel{});
			for (s32 j = 0; j < n; j++)
				for (s32 i = 0; i < n; i++) {
					const s32 m = n * 2;
					const cells::Texel four[4] = { level[(size_t)(2 * j) * m + 2 * i], level[(size_t)(2 * j) * m + 2 * i + 1],
						level[(size_t)(2 * j + 1) * m + 2 * i], level[(size_t)(2 * j + 1) * m + 2 * i + 1] };
					coarser[(size_t)j * n + i] = cells::merged(four, cell * (float)(1 << k));
				}
			level.swap(coarser);
		}
		for (s32 j = 0; j < n; j++)
			for (s32 i = 0; i < n; i++) {
				const cells::Texel &t = level[(size_t)j * n + i];
				if (t.height == Relief::NO)
					continue;
				const size_t at = Relief::texel(k, i, j);
				r.heights[at] = t.height;
				r.tops[at] = cells::packed(t.top);
				r.sides[at] = cells::packed(t.side);
				r.deep[at] = t.wet ? t.deep : Relief::DRY;
				r.low = std::min(r.low, t.height);
				r.high = std::max(r.high, t.height);
			}
	}
	// the rim: what each edge's walls go down to
	r.rim.resize((size_t)4 * TILE);
	for (s32 t = 0; t < TILE; t++) {
		r.rim[t] = cells::topOf(tile, TILE, t);
		r.rim[TILE + t] = cells::topOf(tile, -1, t);
		r.rim[2 * TILE + t] = cells::topOf(tile, t, TILE);
		r.rim[3 * TILE + t] = cells::topOf(tile, t, -1);
	}
	r.smooth.resize((size_t)(TILE + 1) * (TILE + 1));
	for (s32 j = 0; j <= TILE; j++)
		for (s32 i = 0; i <= TILE; i++) {
			const float h = cells::corner(tile, i, j);
			r.smooth[(size_t)j * (TILE + 1) + i] = h;
			if (h != Relief::NO) {
				r.low = std::min(r.low, h);
				r.high = std::max(r.high, h);
			}
		}
	if (r.low > r.high)
		r.low = r.high = 0; // (no cell of it there)
	return r;
}

std::vector<float> paintedPlants(const Tile &tile)
{
	std::vector<float> out((size_t)TILE * TILE * 4, 0.f);
	// each cell's crown voxels' span over its ground (blocks): the third float, (bottom + top · CROWN_SPAN) + 1
	std::vector<std::pair<s32, s32>> spans((size_t)TILE * TILE, { INT32_MAX, INT32_MIN });
	for (const PlantVoxel &v : tile.plants)
		if (v.of == PlantVoxel::Of::Crown && v.i >= 0 && v.i < TILE && v.j >= 0 && v.j < TILE) {
			auto &[low, high] = spans[(size_t)v.j * TILE + v.i];
			low = std::min(low, v.y);
			high = std::max(high, v.y + tile.key.cell());
		}
	for (s32 j = 0; j < TILE; j++)
		for (s32 i = 0; i < TILE; i++) {
			const Cell &c = tile.at(i, j);
			if (c.space)
				continue;
			float *t = &out[((size_t)j * TILE + i) * 4];
			t[3] = 1; // (there: a gap's none, not left out of what's between)
			if (const auto &[low, high] = spans[(size_t)j * TILE + i]; low <= high) {
				const s32 bottom = std::clamp(low - c.ground - 1, 0, CROWN_SPAN - 1), top = std::clamp(high - c.ground - 1, 0, CROWN_SPAN - 1);
				t[2] = (float)(bottom + top * CROWN_SPAN + 1);
			}
			if (c.water > c.ground)
				continue; // (none under water)
			// the undergrowth and the crowns too low for a voxel, as one: what they cover between them, each's colour
			// as much as it covers
			const float under = (float)c.undergrowth_share / 255.f, crowns = (float)c.canopy_share / 255.f;
			if (under + crowns <= 0)
				continue;
			const video::SColorf a = faces::rgb(c.undergrowth), b = faces::rgb(c.leaf);
			const float k = crowns / (under + crowns);
			const video::SColorf mixed(a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k, 1);
			t[0] = 1 - (1 - under) * (1 - crowns);
			t[1] = (float)(mixed.toSColor().color & 0xffffff);
		}
	return out;
}

namespace cells {

// A cell as the tile has it: its top (topOf); its colour from above; its sides' by how steeply it falls to its
// neighbours (or its liquid's)
Texel finest(const Tile &tile, const Palette &palette, s32 i, s32 j)
{
	const Cell &c = tile.at(i, j);
	Texel t;
	if (c.space)
		return t;
	t.wet = c.water > c.ground;
	t.height = topOf(tile, i, j);
	t.top = surface(c, palette);
	if (t.wet) {
		t.side = palette.face(c.liquid, EAST);
		t.deep = (float)(c.water - c.ground);
		return t;
	}
	static const s32 DI[4] = { 1, -1, 0, 0 }, DJ[4] = { 0, 0, 1, -1 };
	s32 drop = 0;
	for (int k = 0; k < 4; k++) {
		const Cell &n = tile.at(i + DI[k], j + DJ[k]);
		if (!n.space)
			drop = std::max(drop, c.ground - n.ground);
	}
	t.side = topsoil(palette, c.top, EAST, (float)drop / (float)tile.key.cell());
	return t;
}

// A cell's top: its water's where that's over its ground (half a block under the block's top, as the near world's),
// else its ground's surface rounded to its voxel; NO where there's no cell
float topOf(const Tile &tile, s32 i, s32 j)
{
	const Cell &c = tile.at(i, j);
	if (c.space)
		return Relief::NO;
	return c.water > c.ground ? (float)c.water + 0.5f : rounded(surface(tile, i, j), (float)tile.key.cell());
}

// Where a cell's ground stands on average (blocks, a block's middle at its y): the near ground's field over it.
// Its corners as the near ground has them, where its cells are columns (a tile of blocks: ground::corner, the
// near world's own call, so the two meet), else the plain mean of the four cells there; the mean of the field
// through them (two triangles, split from corner 0 to 3: ground::Top). A corner with a cell missing (past the
// tile's border, or no place) is the cell's own.
float surface(const Tile &tile, s32 i, s32 j)
{
	const Cell &own = tile.at(i, j);
	if (!ground::SMOOTH) // whole blocks: the cell's top, as the near world draws it
		return (float)own.ground + 0.5f;
	const auto column = [&](s32 a, s32 b) {
		const bool in = a >= -1 && a <= TILE && b >= -1 && b <= TILE && !tile.at(a, b).space;
		const Cell &c = in ? tile.at(a, b) : own;
		return ground::Column{ ground::Kind::Loose, c.ground + 1, ground::SMOOTH ? (int)c.rise : 0 };
	};
	float k[4]; // sixteenths of the world, corners 0 (−x −z), 1 (+x −z), 2 (−x +z), 3 (+x +z)
	for (int q = 0; q < 4; q++) {
		const s32 cx = q & 1, cz = q >> 1;
		std::array<ground::Column, 4> around;
		for (int b = 0; b < 2; b++)
			for (int a = 0; a < 2; a++)
				around[a + 2 * b] = column(i - 1 + cx + a, j - 1 + cz + b);
		if (tile.key.level == 0) {
			k[q] = (float)ground::corner(around, (size_t)((1 - cx) + 2 * (1 - cz)));
		} else {
			k[q] = 0;
			for (const ground::Column &col : around)
				k[q] += (float)col.fine() / 4.f;
		}
	}
	return (2 * k[0] + k[1] + k[2] + 2 * k[3]) / 6.f / (float)ground::STEPS - 0.5f;
}

// A corner of the finest cells (i, j: 0..TILE) as Relief::smooth has it: the cells round it, (i − 1, j − 1) to (i, j)
// (the tile holds its neighbours' ring, so two tiles agree on their shared edge)
float corner(const Tile &tile, s32 i, s32 j)
{
	float ground = 0, water = Relief::NO;
	int dry = 0;
	for (s32 b = j - 1; b <= j; b++)
		for (s32 a = i - 1; a <= i; a++) {
			const Cell &c = tile.at(a, b);
			if (c.space)
				continue;
			if (c.water > c.ground) {
				water = std::max(water, (float)c.water + 0.5f); // (as topOf)
				continue;
			}
			ground += (float)ground::Column{ ground::Kind::Loose, c.ground + 1, ground::SMOOTH ? (int)c.rise : 0 }.fine();
			dry++;
		}
	if (water != Relief::NO)
		return water;
	return dry ? ground / (float)dry / (float)ground::STEPS - 0.5f : Relief::NO;
}

// Four cells as one, a voxel `voxel` blocks across: water where most of them are, at its own level (the highest of
// theirs); else their ground's mean, rounded to the voxel (the near ground's coarsen). Its colours their mean.
Texel merged(const Texel *four, float voxel)
{
	Texel t;
	int there = 0, wet = 0;
	float dry = 0, water = Relief::NO; // the dry ones' heights summed; the wet ones' highest
	float deep = 0;                    // the wet ones' depths summed
	video::SColorf top(0, 0, 0, 0), side(0, 0, 0, 0), wet_side(0, 0, 0, 0);
	for (int q = 0; q < 4; q++) {
		const Texel &f = four[q];
		if (f.height == Relief::NO)
			continue;
		there++;
		wet += f.wet;
		if (f.wet) {
			water = std::max(water, f.height);
			deep += f.deep;
			wet_side = video::SColorf(wet_side.r + f.side.r, wet_side.g + f.side.g, wet_side.b + f.side.b, 1);
		} else
			dry += f.height;
		top = video::SColorf(top.r + f.top.r, top.g + f.top.g, top.b + f.top.b, 1);
		side = video::SColorf(side.r + f.side.r, side.g + f.side.g, side.b + f.side.b, 1);
	}
	if (there == 0)
		return t;
	t.wet = wet * 2 > there;
	t.height = t.wet ? water : rounded(dry / (float)(there - wet), voxel);
	const float k = 1.f / (float)there;
	t.top = video::SColorf(top.r * k, top.g * k, top.b * k, 1);
	t.side = video::SColorf(side.r * k, side.g * k, side.b * k, 1);
	if (t.wet) {
		// (its water's own colour, the wet ones', not a bank's mixed in: what it's lit as, far_globe_shader)
		const float w = 1.f / (float)wet;
		t.deep = deep * w;
		t.side = video::SColorf(wet_side.r * w, wet_side.g * w, wet_side.b * w, 1);
	}
	return t;
}

// to the nearest top a voxel's face can stand at: a block's face (its y + ½), every `voxel` blocks
float rounded(float height, float voxel)
{
	return std::round((height + 0.5f) / voxel) * voxel - 0.5f;
}

u32 packed(const video::SColorf &c)
{
	return c.toSColor().color;
}

} // namespace cells

} // namespace far
