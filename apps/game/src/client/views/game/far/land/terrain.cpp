// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/platform/trace/trace.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include "src/client/views/game/far/land/terrain.h"
#include "src/client/views/game/far/land/stands.h"
#include "src/client/views/game/far/land/kinds.h"
#include "src/client/views/game/far/land/survey.h"
#include "src/client/views/game/far/land/canopy.h"
#include "src/engine/build/make/place/terra_flora.h"
#include "src/engine/runtime/state/map/map.h"
#include <algorithm>
#include <cmath>
#include <limits>

using namespace terragen;

namespace far {

// A body's world code: the horizon's is the home's; another's is found
// from it (terragen/worlds.h), and then the atlas must hold the system's
// bodies. (A viewer of the home alone, the Planetarium, lays out the home.)
WorldCode codeOf(const Horizon &horizon, const planet::Atlas &atlas, int body)
{
	if (body == planet::Atlas::HOME)
		return horizon.world();
	const std::vector<terragen::BodyWorld> worlds =
			terragen::bodyWorlds(horizon.world(), atlas.body(planet::Atlas::HOME).params());
	if ((int)worlds.size() != atlas.bodies())
		throw BaseException("far: the atlas holds " + std::to_string(atlas.bodies()) + " bodies, the world code's system " +
				std::to_string(worlds.size()));
	return worlds.at(body).code;
}

// the horizon's plant species: none is a bug (every horizon is given them)
static const flora::Table &speciesOf(const Horizon &horizon)
{
	if (!horizon.species)
		throw BaseException("far: a horizon with no plant species");
	return *horizon.species;
}

Generator::Generator(const Horizon &horizon, const planet::Atlas &atlas, int body, const std::string &shapes) :
	m_horizon(horizon),
	m_world(terragen::worldFor(codeOf(horizon, atlas, body))),
	m_atlas(atlas),
	m_body(body),
	m_tiling(std::make_unique<Tiling>(atlas.body(body))),
	m_columns(std::make_unique<terra::Columns>(*m_world, horizon.content.blocks, horizon.water_level, body)),
	m_land(std::make_unique<terra::AtlasLand>(*m_columns, m_atlas)),
	m_forest(std::make_unique<flora::Forest>(m_world->code().seed_hash, speciesOf(horizon))),
	m_stands(std::make_unique<Stands>(Stands::Opts{ /*world*/ *m_world, /*atlas*/ m_atlas, /*body*/ body,
			/*tiling*/ *m_tiling, /*columns*/ *m_columns, /*forest*/ *m_forest, /*leaf*/ horizon.content.leaf, /*shapes*/ shapes })),
	m_kinds(std::make_unique<Kinds>(Kinds::Opts{ /*forest*/ *m_forest, /*stands*/ *m_stands }))
{
}

Generator::~Generator() = default;

static Cell cellOf(const terra::Columns &columns, const terra::Column &c)
{
	const terra::Blocks &b = columns.blocks();
	Cell cell{};
	if (c.space) {
		cell.space = true;
		cell.ground = cell.water = columns.waterLevel(); // the wall's face toward it runs down to the sea
		return cell;
	}
	auto solid = [&](s32 y) {
		MapNode n = columns.node(c, y);
		content_t id = n.getContent();
		// a cave or spring opening at a cliff: show the rock it's cut in
		return id == CONTENT_AIR || id == b.water || id == b.lava ? MapNode(b.stone) : n;
	};
	cell.ground = c.height;
	cell.rise = (s8)c.rise;
	cell.top = solid(c.height);
	cell.top_end = c.top_end;
	cell.filler_end = c.filler_end;
	cell.filler = c.top_end > c.filler_end ? solid(c.top_end) : cell.top;
	cell.rock = solid(std::min(c.filler_end, c.height - c.soil));
	cell.water = c.height;
	if (c.water > c.height) {
		cell.water = c.water;
		cell.liquid = columns.node(c, c.water);
	}
	return cell;
}

Cell Generator::seenAt(const terragen::Place &place) const
{
	return cellOf(*m_columns, m_columns->atPlace(place));
}

s32 Generator::surfaceAt(const planet::Atlas::Cell &cell) const
{
	const Cell c = cellOf(*m_columns, m_columns->atPlace(m_atlas.place(cell)));
	return std::max(c.ground, c.water);
}

s32 Generator::groundAt(const planet::Atlas::Cell &cell) const
{
	return cellOf(*m_columns, m_columns->atPlace(m_atlas.place(cell))).ground;
}

terra::Column Generator::storageColumn(s32 x, s32 z) const
{
	const std::optional<int> b = m_atlas.bodyAt({ x, 0, z });
	if (b && *b != m_body)
		throw std::logic_error("far::Generator: storage column (" + std::to_string(x) + ", " + std::to_string(z) +
				") is body " + std::to_string(*b) + "'s, these are body " + std::to_string(m_body) + "'s");
	const std::optional<terragen::Place> place = m_atlas.place({ x, 0, z });
	return place ? m_columns->atPlace(*place) : m_columns->nothing();
}

Cell Generator::column(s32 x, s32 z) const
{
	const terra::Column c = storageColumn(x, z);
	if (c.space)
		throw BaseException("far::Generator::column: storage column (" + std::to_string(x) + ", " +
				std::to_string(z) + ") is no place on the planet");
	return cellOf(*m_columns, c);
}

/*
	An atlas tile (far/tiling.h): each cell the column of the atlas cell it
	stands for at the surface layer, as the generator builds it there
	(terra::AtlasLand's rule: the column at the cell's place; noise at its
	stored node), leaving out what's narrower than its cells (World::Coarse).
	A cell the atlas has none of (trimmed, or past the
	grid) is space: nothing drawn, and its neighbours draw no cliff toward it
	(the region across the seam draws that ground).
*/
Tile Generator::build(const TileKey &key) const
{
	return made(key, Made::Built);
}

Tile Generator::sketch(const TileKey &key) const
{
	return made(key, Made::Sketched);
}

namespace {

const terragen::fix TREE_CHANCE = terragen::ONE * 85 / 100; // of a spot's, at full cover (terragen's cover: its tree roll)
const float SPOT_AREA = 25;                                 // blocks a tree spot stands for (terragen's SPOT_CELL²)
const float LATTICE = 0.25f; // how far crowns' cover is the lattice's (touching, none overlapping) over strewn at random's

} // namespace

// Cells between those a tile's plants' kinds are chosen at (made): at level 0 a clump's narrower than twice it
// (flora's SCALES), coarser, each cell's a mix of many clumps anyway and a kind's region (hundreds of blocks) wider
constexpr s32 GROWN_EVERY = 4;
static_assert(TILE % GROWN_EVERY == 0);

// How closely a tile's land is surveyed (survey.h): what's filled stays within this many of its cells of the land
// (sprint 149: half a cell kept a level-0 tile within a few sixteenths of its columns on average)
constexpr float BUILT_WITHIN = 0.5f;

void Generator::bake() const
{
	if (!m_world->code().processes.life || m_horizon.content.leaf == CONTENT_IGNORE)
		return; // (nothing grows)
	terragen::Step step(m_horizon.code, "plants' shapes", (int64_t)m_stands->trees());
	m_stands->bake([&] { step.advance(); });
}

Tile Generator::made(const TileKey &key, Made how) const
{
	Tile tile;
	tile.key = key;
	tile.cells.resize((size_t)(TILE + 2) * (TILE + 2));
	const terragen::Atlas &atlas = m_atlas.body(m_body);
	// rivers their own width: a coarse cell shows one where its middle's on it
	// (widened to show on every cell they crossed, they swelled from afar;
	// sprint 114)
	const World::Coarse coarse(*m_world, (int64_t)key.cell(), false);
	// each cell's column, read where its land changes and filled between (survey.h): none where there's no land
	TF_ZONE("Far tile: columns");
	const survey::Read read = [&] {
		TF_ZONE("Far tile: survey");
		return survey::of({ /* land */ [&](s32 i, s32 j) {
								const terragen::Atlas::Cell cell = m_tiling->middle(key, i, j);
								return m_tiling->inGrid(key, cell) && atlas.exists(cell);
							},
				/* read */ [&](s32 i, s32 j) { return m_columns->atPlace(m_atlas.place(planet::Atlas::Cell(m_body, m_tiling->cell(key, i, j)))); },
				/* limit */ (float)key.cell() * BUILT_WITHIN,
				/* reading: a sketch's where its lines cross (at speed it's most of the work, and what's seen first is
				   its grain, not its detail: read on its lattice's midpoints too it cost twice as much, and the near
				   ground stood in for a third longer at 1 000 b/s; sprint 150); a built tile's every cell: filled from
				   the nearest read, a cell took its materials and plants from it, and coarse tiles showed them in
				   squares, a level off the next by twice what reading costs (sprint 153: a cold load 18% longer;
				   TestFarLevels) */
				how == Made::Sketched ? survey::Ask::Reading::Crossings : survey::Ask::Reading::Every });
	}();
	trace::count("Far tile: columns read [#]", (double)read.reads, trace::Fold::Sum);
	const std::vector<std::optional<terra::Column>> &columns = read.columns;
	// a sketch's trees as a coarser tile's, averaged (each tree stood was most of a fine tile's sketch)
	const bool averaged = key.level > Stands::STAMPED || how == Made::Sketched;
	const bool grows = m_world->code().processes.life && m_horizon.content.leaf != CONTENT_IGNORE;
	const auto growsOn = [](const terra::Column &c) { return !c.space && !c.water_above && !c.lava; };
	// what grows, mixed (Kinds) at a cell in GROWN_EVERY each way and blended across the cells between: one spot's
	// draw taken by the cells round it made squares from afar, each one lineage's colour (sprint 152)
	const s32 spacing = GROWN_EVERY * key.cell();
	std::vector<std::optional<Kinds::Mix>> mixes(columns.size());
	// (each read's cover: how thick it grows, cheap, a cell's own)
	std::vector<std::optional<terragen::Cover>> covers(columns.size());
	const auto coverAt = [&](size_t k) -> const terragen::Cover & {
		std::optional<terragen::Cover> &cover = covers[read.from[k]];
		if (!cover)
			cover = m_world->cover(columns[read.from[k]]->at, columns[read.from[k]]->ground);
		return *cover;
	};
	const auto mixAt = [&](size_t k) -> const Kinds::Mix & {
		std::optional<Kinds::Mix> &mix = mixes[k];
		if (!mix) {
			const planet::Atlas::Spot spot = m_atlas.spotOf(planet::Atlas::Cell(m_body, m_tiling->cell(key, (s32)(k % (TILE + 2)) - 1, (s32)(k / (TILE + 2)) - 1)));
			mix = m_kinds->at(*columns[k], coverAt(k), spot.x, spot.z, spacing);
		}
		return *mix;
	};
	// a cell's mix: its lattice corners' (the lattice's every GROWN_EVERY from the rim's: TILE a multiple of it, a
	// neighbour's the same), weighed by nearness, those that grow; else its own
	const auto blended = [&](s32 i, s32 j, size_t k) {
		const s32 p = i + 1, q = j + 1, p0 = p - p % GROWN_EVERY, q0 = q - q % GROWN_EVERY;
		const float tp = (float)(p - p0) / GROWN_EVERY, tq = (float)(q - q0) / GROWN_EVERY;
		Kinds::Mix four[4];
		float weights[4];
		size_t n = 0;
		float sum = 0;
		for (int c = 0; c < 4; c++) {
			const s32 a = p0 + (c & 1) * GROWN_EVERY, b = q0 + (c >> 1) * GROWN_EVERY;
			const float w = ((c & 1) ? tp : 1 - tp) * ((c >> 1) ? tq : 1 - tq);
			if (w <= 0 || a > TILE + 1 || b > TILE + 1)
				continue;
			const size_t corner = (size_t)b * (TILE + 2) + (size_t)a;
			if (!columns[corner] || !growsOn(*columns[corner]))
				continue;
			four[n] = mixAt(corner);
			weights[n++] = w;
			sum += w;
		}
		if (n == 0)
			return mixAt(k);
		for (size_t c = 0; c < n; c++)
			weights[c] /= sum;
		return Kinds::between(four, weights, n);
	};
	for (s32 j = -1; j <= TILE; j++)
		for (s32 i = -1; i <= TILE; i++) {
			Cell &out = tile.at(i, j);
			const size_t k = (size_t)(j + 1) * (TILE + 2) + (i + 1);
			const std::optional<terra::Column> &column = columns[k];
			// past its grid's box a region's chart only carries on (and can come
			// back round into its territory): no cell, whatever exists() says
			if (!column) {
				out = Cell{};
				out.space = true;
				out.ground = out.water = std::numeric_limits<s32>::max() / 2;
				continue;
			}
			out = cellOf(*m_columns, *column);
			if (!growsOn(*column) || !grows)
				continue;
			const terragen::Cover &cover = coverAt(k);
			const Kinds::Mix mix = blended(i, j, k);
			const u8 share = (u8)std::clamp((int)std::lround((float)terragen::mul(cover.density, terra::GROUND_PLANTS) / terragen::ONE * mix.under_of * 255), 0, 255);
			if (mix.under != 0 && share > 0) {
				out.undergrowth = mix.under;
				out.undergrowth_share = share;
			}
			// a forest where its trees are narrower than a cell, seen as the near world's from above (canopy.h)
			if (averaged && mix.trees_of > 0 && mix.area > 0) {
				const Crowns crowns = covering(Crown{ mix.area, mix.low, mix.high, mix.leaf }, cover);
				const float roll = canopy::rollOf(m_tiling->cell(key, i, j));
				const canopy::Seen seen = canopy::of(column->height, crowns.low, crowns.high, crowns.covered, key.cell(), roll);
				// (a column of it one kind, by the roll's low bits: as a tree is one kind)
				const u32 kind = mix.pick(std::fmod(roll * 4096.f, 1.f));
				for (s32 y = seen.from; seen.voxels() && y <= seen.to; y += key.cell())
					tile.plants.push_back({ (s16)i, (s16)j, y, kind, PlantVoxel::Of::Crown });
				if (seen.shade > 0) {
					out.canopy_share = (u8)std::lround(seen.shade * 255);
					out.leaf = crowns.leaf;
				}
			}
		}
	if (averaged)
		return tile;
	TF_ZONE("Far tile: stands");
	m_stands->into(tile, columns);
	return tile;
}


double Generator::treesAt(const terragen::Place &place, int32_t x, int32_t z) const
{
	const terra::Column c = m_columns->atPlace(place);
	if (c.space || c.water_above || c.lava)
		return 0;
	const terragen::Cover cover = m_world->cover(c.at, c.ground);
	if (!terra::treeAt(*m_forest, c, cover, x, z))
		return 0;
	return (double)terragen::mul(cover.density, TREE_CHANCE) / terragen::ONE / SPOT_AREA;
}

std::optional<flora::Site> Generator::siteAt(s32 x, s32 z, flora::Forest::Layer layer) const
{
	const terra::Column c = storageColumn(x, z);
	if (c.space || c.water_above || c.lava)
		return std::nullopt;
	return terra::siteOf(c, m_world->cover(c.at, c.ground), layer);
}

uint32_t Generator::seed() const
{
	return m_world->code().seed_hash;
}

std::pair<double, double> Generator::averagedAt(const terragen::Place &place, int32_t x, int32_t z) const
{
	const terra::Column c = m_columns->atPlace(place);
	if (c.space || c.water_above || c.lava)
		return { 0, 0 };
	const terragen::Cover cover = m_world->cover(c.at, c.ground);
	const Kinds::Mix mix = m_kinds->at(c, cover, x, z, 1);
	if (mix.trees_of <= 0 || mix.area <= 0)
		return { 0, 0 };
	const Crowns crowns = covering(Crown{ mix.area, mix.low, mix.high, mix.leaf }, cover);
	return { std::min(1.f, crowns.covered), crowns.covered >= 0.5f ? crowns.high + 1 : 0 };
}

double Generator::coverAt(const terragen::Place &place) const
{
	const terra::Column c = m_columns->atPlace(place);
	if (c.space || c.water_above || c.lava)
		return 0;
	return (double)m_world->cover(c.at, c.ground).density / terragen::ONE;
}

Generator::Finest Generator::finest(const terragen::Atlas::Cell &cell) const
{
	const std::vector<terragen::Atlas::Grid> &grids = m_atlas.body(m_body).grids();
	for (s32 face = 0; face < (s32)grids.size(); face++) {
		const terragen::Atlas::Grid &g = grids[face];
		if (g.region != cell.region || g.index != cell.index)
			continue;
		const s32 x = (s32)((cell.i - g.low[0]) / TILE), z = (s32)((cell.j - g.low[1]) / TILE);
		const std::tuple<s32, s32, s32> at{ face, x, z };
		std::lock_guard<std::mutex> hold(m_finest_lock);
		auto found = m_finest.find(at);
		if (found == m_finest.end())
			found = m_finest.emplace(at, build(TileKey{ 0, x, z, face })).first;
		const s32 i = (s32)((cell.i - g.low[0]) % TILE), j = (s32)((cell.j - g.low[1]) % TILE);
		Finest out{ found->second.at(i, j), false, 0 };
		// (its trunk's foot: on the ground, or over a shallow standing on it, as a tree beside a stream stands out over it)
		const s32 base = out.cell.water > out.cell.ground ? std::min(out.cell.water + 1, out.cell.ground + 4) : out.cell.ground + 1;
		for (const PlantVoxel &v : found->second.plants)
			if (v.i == i && v.j == j) {
				out.trunk |= v.of == PlantVoxel::Of::Wood && (v.y == out.cell.ground + 1 || v.y == base);
				if (v.of == PlantVoxel::Of::Crown)
					out.crown = std::max(out.crown, v.y - out.cell.ground);
			}
		return out;
	}
	throw BaseException("far view: an atlas cell in no grid of its body");
}


// A forest from afar, where its trees are under a cell: the share of the ground their crowns cover (spots this
// often a tree, each crown its footprint, falling where they fall: 1 − e^(−trees a block × footprint)), their layer at
// its crowns' mean height. As Stands' voxels, on average.
Generator::Crowns Generator::covering(const Crown &crown, const terragen::Cover &cover)
{
	const float trees = (float)terragen::mul(cover.density, TREE_CHANCE) / terragen::ONE / SPOT_AREA;
	// (their spots a jittered lattice, crowns overlap less than strewn at random would, 1 − e^−covered: part the way to
	// the lattice's own, all of it covered till they touch; sprint 140's crowns, larger and mixed, showed the gap)
	const float laid = trees * (float)crown.area;
	const float covered = LATTICE * std::min(1.f, laid) + (1 - LATTICE) * (1 - std::exp(-laid));
	return Crowns{ covered, std::max(0.f, crown.low), std::max(crown.low, crown.high), crown.leaf };
}

} // namespace far
