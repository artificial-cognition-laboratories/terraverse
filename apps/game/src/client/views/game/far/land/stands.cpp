// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/trace/trace.h"
#include "src/client/views/game/far/land/stands.h"
#include "src/server/world/generate/place/terra_flora.h"
#include "src/server/world/generate/place/terra_standing.h"
#include "library/life/flora/derive/mesh.h"
#include "library/life/flora/derive/voxels.h"
#include "src/shared/base/exceptions.h"
#include "src/shared/platform/system/filesys.h"
#include "src/shared/platform/system/log.h"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <unordered_map>

namespace far {

namespace {

const s32 REACH = 8; // blocks a crown reaches past its foot's column: trees standing that far past a tile reach in

// a / b, rounded down
int64_t down(int64_t a, int64_t b)
{
	return a >= 0 ? a / b : -((-a + b - 1) / b);
}

// How much of a tile's voxel its plants fill: their whole-block voxels in it, and their colours
struct Count
{
	s32 leaf = 0, wood = 0, under = 0; // a tree's leaves, its wood, the leaves of the plants under them
	u32 colour = 0, bark = 0; // 0xRRGGBB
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
	const int64_t i0 = first.i - s / 2, j0 = first.j - s / 2;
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
				c.bark = shape.bark;
			} else {
				(tree ? c.leaf : c.under)++;
				c.colour = shape.leaf;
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
			// its column: its own, or its cell's (its place's roll and spot all the same: the cover's read at it)
			const terra::Column column = key.level > EXACT && cells && *cells ? **cells : o.columns.atPlace(place);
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
			stand(shapeOf(st->id, true), fi, fj, column.height + 1, st->sloped ? downhill(cell, st->mirror) : st->turn, st->mirror, true);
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
			tile.plants.push_back({ (s16)ci, (s16)cj, y, c.colour, c.leaf >= c.under ? PlantVoxel::Of::Crown : PlantVoxel::Of::Under });
	}
}

Stands::Footprint Stands::footprintOf(uint32_t id) const
{
	const Shape &shape = shapeOf(id, true);
	// its leaves' columns: each the lowest and highest of them
	std::map<std::pair<s32, s32>, std::pair<s32, s32>> columns;
	for (const Shape::Voxel &v : shape.voxels)
		if (!v.wood) {
			auto [it, fresh] = columns.try_emplace({ v.dx, v.dz }, v.dy, v.dy);
			it->second.first = std::min<s32>(it->second.first, v.dy);
			it->second.second = std::max<s32>(it->second.second, v.dy);
		}
	Footprint out{ (s32)columns.size(), 0, 0, shape.leaf };
	for (const auto &[at, span] : columns) {
		out.low += (float)span.first;
		out.high += (float)span.second;
	}
	if (out.area) {
		out.low /= (float)out.area;
		out.high /= (float)out.area;
	}
	return out;
}

Stands::Footprint Stands::footprintOf(int lineage, float height) const
{
	std::pair<Footprint, float> reference;
	bool known = false;
	{
		std::lock_guard<std::mutex> hold(m_lock);
		if (const auto found = m_references.find(lineage); found != m_references.end()) {
			reference = found->second;
			known = true;
		}
	}
	if (!known) {
		const flora::Site even;
		const flora::Traits t = flora::traits(o.forest.all()[lineage], even);
		reference = { footprintOf(flora::Forest::idOf(lineage, even, 0)), std::max(1.f, (float)t.gene(flora::Gene::Height) / terragen::ONE) };
		std::lock_guard<std::mutex> hold(m_lock);
		m_references.emplace(lineage, reference);
	}
	const float k = height / reference.second;
	return { (s32)std::lround(reference.first.area * k * k), reference.first.low * k, reference.first.high * k, reference.first.leaf };
}
int Stands::downhill(const terragen::Atlas::Cell &cell, bool mirror) const
{
	static const int SIDES[4][2] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
	const terragen::Atlas &atlas = o.atlas.body(o.body);
	int best = 0;
	s32 lowest = S32_MAX;
	for (int k = 0; k < 4; k++) {
		terragen::Atlas::Cell n = cell;
		n.i += SIDES[k][0];
		n.j += SIDES[k][1];
		if (!atlas.exists(n))
			continue;
		const terra::Column c = o.columns.atPlace(o.atlas.place(planet::Atlas::Cell(o.body, n)));
		if (c.space)
			continue;
		const s32 at = c.height * 16 + std::clamp(c.rise, -8, 7);
		if (at < lowest) {
			lowest = at;
			best = k;
		}
	}
	return mirror ? (best + 2) % 4 : best;
}

// A plant's whole-block voxels, worked out once: its wood as the map holds it (the nodes the generator cuts it into,
// terra::woodNodes: not drawn from afar some other way, or the far view's trunks and the near world's part), its
// leaves (and what's green: drawn, never the map's) as the near view draws it at a block a voxel.
const Stands::Shape &Stands::shapeOf(uint32_t id, bool tree) const
{
	{
		std::lock_guard<std::mutex> hold(m_lock);
		if (const auto found = m_shapes.find(id); found != m_shapes.end())
			return found->second;
	}
	// kept from another session, else made (and kept): growing a tree and cutting its wood is most of a tile's work
	std::optional<Shape> shape = kept(id, tree);
	if (shape) {
		trace::count("Far tile: shapes read [#]", 1, trace::Fold::Sum);
	} else {
		TF_ZONE("Far tile: shape grown");
		shape = made(id, tree);
		keep(id, tree, *shape);
		trace::count("Far tile: shapes grown [#]", 1, trace::Fold::Sum);
	}
	std::lock_guard<std::mutex> hold(m_lock);
	return m_shapes.emplace(id, std::move(*shape)).first->second;
}

Stands::Shape Stands::made(uint32_t id, bool tree) const
{
	Shape shape;
	const flora::Colours colours = o.forest.traitsOf(id).colours;
	shape.bark = colours.bark;
	shape.leaf = colours.leaf;
	const std::shared_ptr<const flora::Graph> graph = o.forest.graph(id);
	flora::Grown wood;
	wood.graph = *graph;
	for (const flora::Beam &b : flora::beams(*graph))
		if (flora::solid(b, graph->grain))
			wood.wood.push_back(b);
	if (tree)
		for (const v3s16 &n : terra::woodNodes(wood, 0, false))
			shape.voxels.push_back({ n.X, n.Y, n.Z, true });
	// (a small plant's all drawn: the map keeps only its sprig, never its wood)
	for (const flora::mesh::Voxel &v : flora::mesh::voxels(*graph, 1, tree ? flora::mesh::Wood::Thin : flora::mesh::Wood::All))
		if (!tree || (v.part != flora::Part::Wood && v.part != flora::Part::Branch))
			shape.voxels.push_back({ (s16)v.at[0], (s16)v.at[1], (s16)v.at[2], false });
	return shape;
}

namespace {

const char SHAPE_MAGIC[4] = { 'F', 'S', 'H', '2' }; // 2: its colours exact (1: a palette's)

std::string shapePath(const std::string &dir, uint32_t id, bool tree)
{
	char name[32];
	std::snprintf(name, sizeof(name), "%08x%s.shape", id, tree ? "t" : "s");
	return dir + DIR_DELIM + name;
}

} // namespace

// A plant's shape as kept: none if it isn't, or is another layout's (made again, and written over).
std::optional<Stands::Shape> Stands::kept(uint32_t id, bool tree) const
{
	if (o.shapes.empty())
		return std::nullopt;
	std::ifstream in(shapePath(o.shapes, id, tree), std::ios::binary);
	char magic[4];
	if (!in || !in.read(magic, 4) || std::memcmp(magic, SHAPE_MAGIC, 4) != 0)
		return std::nullopt;
	Shape shape;
	u32 count = 0;
	in.read((char *)&shape.bark, 4).read((char *)&shape.leaf, 4).read((char *)&count, 4);
	shape.voxels.resize(count);
	for (Shape::Voxel &v : shape.voxels) {
		u8 wood = 0;
		in.read((char *)&v.dx, 2).read((char *)&v.dy, 2).read((char *)&v.dz, 2).read((char *)&wood, 1);
		v.wood = wood != 0;
	}
	if (!in)
		return std::nullopt; // (cut short: made again)
	return shape;
}

// Written whole under another name, then moved over (safeWriteToFile): a reader never sees half of one. One that can't
// be kept is said in the log and grown again another time: a cache never ends the session.
void Stands::keep(uint32_t id, bool tree, const Shape &shape) const
{
	if (o.shapes.empty())
		return;
	std::string out(SHAPE_MAGIC, 4);
	out.append((const char *)&shape.bark, 4).append((const char *)&shape.leaf, 4);
	const u32 count = (u32)shape.voxels.size();
	out.append((const char *)&count, 4);
	for (const Shape::Voxel &v : shape.voxels) {
		out.append((const char *)&v.dx, 2).append((const char *)&v.dy, 2).append((const char *)&v.dz, 2);
		out.push_back((char)v.wood);
	}
	const std::string to = shapePath(o.shapes, id, tree);
	if (!fs::CreateAllDirs(o.shapes) || !fs::safeWriteToFile(to, out))
		errorstream << "far plants: can't keep a plant's shape at " << to << std::endl;
}

} // namespace far
