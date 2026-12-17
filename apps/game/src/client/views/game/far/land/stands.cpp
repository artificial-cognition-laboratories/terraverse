// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/land/stands.h"
#include "src/server/world/generate/place/terra_standing.h"
#include "library/platform/trace/trace.h"
#include <algorithm>
#include <array>
#include <unordered_map>

namespace far {

namespace {

const s32 REACH = 8; // blocks a crown reaches past its foot's column: trees standing that far past a tile reach in
const int SIDES[4][2] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } }; // (Stands::downhill's ways: +i, +j, −i, −j)

// How much of a tile's voxel its plants fill: their whole-block voxels in it, and their colours
struct Count
{
	s32 leaf = 0, wood = 0, under = 0; // a tree's leaves, its wood, the leaves of the plants under them
	u32 bark = 0; // 0xRRGGBB
	// its green's colour, each channel summed by how much of it each part fills (a crown's flowers among its leaves
	// as the near view shows them: its colour was its kind's leaf alone, the last stamped, its blossom gone)
	std::array<s64, 3> green{};
	void add(u32 rgb, s32 amount)
	{
		green[0] += (s64)((rgb >> 16) & 255) * amount;
		green[1] += (s64)((rgb >> 8) & 255) * amount;
		green[2] += (s64)(rgb & 255) * amount;
	}
	u32 colour() const
	{
		const s64 n = std::max<s64>(leaf + under, 1);
		return (u32)((green[0] + n / 2) / n << 16 | (green[1] + n / 2) / n << 8 | (green[2] + n / 2) / n);
	}
};

} // namespace

void Stands::into(Tile &tile, const std::vector<std::optional<terra::Column>> &columns) const
{
	const TileKey &key = tile.key;
	if (key.level > STAMPED || !o.world.code().processes.life || o.leaf == CONTENT_IGNORE)
		return;
	const s32 s = key.cell();
	const terragen::Atlas &atlas = o.atlas.body(o.body);
	// the tile's finest cells, from its first cell's low corner, and REACH past every side
	const terragen::Atlas::Cell first = o.tiling.cell(key, 0, 0);
	const int64_t i0 = first.i, j0 = first.j;
	// its voxels' fill, by cell and height: ((i + 1) · (TILE + 2) + (j + 1)) · 2²⁰ + the voxel's height (offset)
	std::unordered_map<int64_t, Count> counts;
	const auto keyOf = [](int64_t ci, int64_t cj, int64_t yi) { return ((ci + 1) * (TILE + 2) + (cj + 1)) * (1 << 20) + (yi + (1 << 19)); };
	// a plant's whole-block voxels stood on its foot (fine cell fi, fj; its floor's block), mirrored and turned
	const auto stand = [&](const Shape &shape, int64_t fi, int64_t fj, s32 floor, int turn, bool mirror, bool tree) {
		for (const Shape::Voxel &v : shape.voxels) {
			s32 x = mirror ? -v.dx : v.dx, z = v.dz;
			for (int k = 0; k < turn; k++)
				std::tie(x, z) = std::make_pair(-z, x);
			const int64_t ci = down(fi + x - i0, s), cj = down(fj + z - j0, s);
			if (ci < -1 || ci > TILE || cj < -1 || cj > TILE)
				continue;
			Count &c = counts[keyOf(ci, cj, down(floor + v.dy, s))];
			if (v.wood) {
				c.wood++;
				c.bark = shape.colours.bark;
			} else {
				(tree ? c.leaf : c.under)++;
				c.add(flora::colourOf(v.part, shape.colours), 1);
			}
		}
	};
	// a tree's merged shape stamped, its foot's voxel (fine cell fi, fj; its floor's block)
	const auto stamp = [&](const Merged &m, const flora::Colours &colours, int64_t fi, int64_t fj, s32 floor, int turn, bool mirror) {
		const int64_t bi = down(fi - i0, s), bj = down(fj - j0, s), by = down(floor, s);
		for (const Merged::Voxel &v : m.voxels) {
			s32 x = mirror ? -v.di : v.di, z = v.dj;
			for (int k = 0; k < turn; k++)
				std::tie(x, z) = std::make_pair(-z, x);
			const int64_t ci = bi + x, cj = bj + z;
			if (ci < -1 || ci > TILE || cj < -1 || cj > TILE)
				continue;
			Count &c = counts[keyOf(ci, cj, by + v.dy)];
			if (v.wood) {
				c.wood += v.wood;
				c.bark = colours.bark;
			}
			if (v.leaf) {
				c.leaf += v.leaf;
				for (int t = 0; t < TONES; t++)
					if (v.tones[t])
						c.add(toneColour(t, colours), v.tones[t]);
			}
		}
	};
	const auto columnOf = [&](int64_t ci, int64_t cj) -> const std::optional<terra::Column> * {
		return ci >= -1 && ci <= TILE && cj >= -1 && cj <= TILE ? &columns[(size_t)(cj + 1) * (TILE + 2) + (ci + 1)] : nullptr;
	};

	// past the tile's edge, whether the atlas has a cell there: asked once a cell a tile's cell across (its own test is
	// dear, and the margin's columns are thousands)
	std::unordered_map<int64_t, bool> beyond;
	const auto there = [&](const terragen::Atlas::Cell &cell, int64_t ci, int64_t cj) {
		auto [it, fresh] = beyond.try_emplace(ci * 1000003 + cj, false);
		if (fresh)
			it->second = o.tiling.inGrid(key, cell) && atlas.exists(cell);
		return it->second;
	};
	// the trees: every tree spot of its finest cells, and REACH past them (counted, for the debugger: whether the
	// columns visited or the trees stood are a tile's cost)
	double visited = 0, spots = 0, trees = 0;
	for (int64_t fj = j0 - s - REACH; fj < j0 + (TILE + 1) * s + REACH; fj++)
		for (int64_t fi = i0 - s - REACH; fi < i0 + (TILE + 1) * s + REACH; fi++) {
			terragen::Atlas::Cell cell = first;
			cell.i = fi;
			cell.j = fj;
			// in a cell the tile has land in, it's there; past the tile's edge, asked
			const int64_t ci = down(fi - i0, s), cj = down(fj - j0, s);
			const std::optional<terra::Column> *cells = columnOf(ci, cj);
			if (cells ? !*cells : !there(cell, ci, cj))
				continue;
			visited++;
			const planet::Atlas::Cell at(o.body, cell);
			const terragen::Place place = o.atlas.place(at);
			if (!o.world.treeSpot(place))
				continue;
			spots++;
			// its column: its cell's, the ground the tile stands it on (at level 0 its own, read; read for each tree, it was
			// 40% of a fine tile's trees; sprint 149), or past the tile's its own (its place's roll and spot all the same:
			// the cover's read at it)
			const terra::Column column = cells && *cells ? **cells : o.columns.atPlace(place);
			if (column.space || column.water_above || column.lava)
				continue;
			const terragen::Cover cover = o.world.cover(place, column.ground);
			if (!cover.tree)
				continue;
			const planet::Atlas::Spot spot = o.atlas.spotOf(at);
			// (at the spot's own place, as the generator's column is: a cell's column stands a way off, and where a plant
			// is decides which lineages are near their homes)
			terra::Column here = column;
			here.at = place;
			const std::optional<terra::Standing> st = terra::standing(o.forest, here, cover, spot.x, spot.z);
			if (!st || !st->tree)
				continue;
			// on a slope, turned to face down it, as the generator turns it (terra::Planting::downhill)
			// (the ground beside it: the tile's cell that way, or past the tile's, read)
			const auto beside = [&](int k) -> std::optional<s32> {
				std::optional<terra::Column> read;
				const std::optional<terra::Column> *c = columnOf(ci + SIDES[k][0], cj + SIDES[k][1]);
				if (!c) {
					terragen::Atlas::Cell n = cell;
					n.i += SIDES[k][0];
					n.j += SIDES[k][1];
					if (atlas.exists(n))
						read = o.columns.atPlace(o.atlas.place(planet::Atlas::Cell(o.body, n)));
					c = &read;
				}
				if (!*c || (*c)->space)
					return std::nullopt;
				return (*c)->height * 16 + std::clamp((*c)->rise, -8, 7);
			};
			const int turn = st->sloped ? downhill(beside, st->mirror) : st->turn;
			if (s >= MERGED)
			{
				const flora::Traits t = o.forest.traitsOf(st->id);
				const float height = (float)t.gene(flora::Gene::Height) / terragen::ONE;
				const s32 steps = std::clamp<s32>((s32)std::lround(HEIGHT_STEPS * height / referenceHeight(st->lineage)), 1, 8 * HEIGHT_STEPS);
				stamp(mergedOf(st->lineage, s, steps), t.colours, fi, fj, column.height + 1, turn, st->mirror);
			}
			else
				stand(shapeOf(st->id, true), fi, fj, column.height + 1, turn, st->mirror, true);
			trees++;
		}
	trace::count("Far tile: columns visited [#]", visited, trace::Fold::Sum);
	trace::count("Far tile: tree spots [#]", spots, trace::Fold::Sum);
	trace::count("Far tile: trees stood [#]", trees, trace::Fold::Sum);
	// at a block a cell, the plants between them too, each its own voxels (coarser, one covers too little of a cell to
	// fill it: the ground's shade, Generator::undergrowth)
	if (key.level == 0)
		for (s32 j = -1; j <= TILE; j++)
			for (s32 i = -1; i <= TILE; i++) {
				const std::optional<terra::Column> *cells = columnOf(i, j);
				if (!cells || !*cells)
					continue;
				const terra::Column &column = **cells;
				const terragen::Atlas::Cell cell = o.tiling.cell(key, i, j);
				const planet::Atlas::Cell at(o.body, cell);
				const terragen::Place place = o.atlas.place(at);
				if (column.space || column.water_above || column.lava || o.world.treeSpot(place))
					continue;
				const terragen::Cover cover = o.world.cover(column.at, column.ground);
				const planet::Atlas::Spot spot = o.atlas.spotOf(at);
				const std::optional<terra::Standing> st = terra::standing(o.forest, column, cover, spot.x, spot.z);
				if (st && !st->tree)
					stand(shapeOf(st->id, false), cell.i, cell.j, column.height + 1, st->turn, st->mirror, false);
			}

	// the voxels their plants fill, coloured by what fills most of them: wood where a run of it goes through and the
	// crowns' leaves don't outnumber it (a trunk's never left out under its crown, nor hidden by the undergrowth at
	// its foot; but branches run all through a crown, and a run of one made a coarse voxel brown, so crowns read brown
	// further out); else leaves where they fill a FILLth of it; none under its cell's ground
	const s64 volume = (s64)s * s * s;
	for (const auto &[at, c] : counts) {
		const s32 ci = (s32)(at / (1 << 20) / (TILE + 2)) - 1, cj = (s32)(at / (1 << 20) % (TILE + 2)) - 1;
		const s32 y = (s32)((at % (1 << 20)) - (1 << 19)) * s;
		const Cell &cell = tile.at(ci, cj);
		if (cell.space || y + s - 1 <= cell.ground)
			continue;
		// (a block across, the voxel's the world's block, and the world's wood is where crowns overlap a trunk)
		if (c.wood >= s && (s == 1 || c.wood >= c.leaf))
			tile.plants.push_back({ (s16)ci, (s16)cj, y, c.bark, PlantVoxel::Of::Wood });
		else if ((s64)(c.leaf + c.under) * FILL >= volume)
			tile.plants.push_back({ (s16)ci, (s16)cj, y, c.colour(), c.leaf >= c.under ? PlantVoxel::Of::Crown : PlantVoxel::Of::Under });
	}
}

int Stands::downhill(const std::function<std::optional<s32>(int k)> &beside, bool mirror)
{
	int best = 0;
	s32 lowest = S32_MAX;
	for (int k = 0; k < 4; k++) {
		const std::optional<s32> at = beside(k);
		if (at && *at < lowest) {
			lowest = *at;
			best = k;
		}
	}
	return mirror ? (best + 2) % 4 : best;
}

} // namespace far
