// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/trace/trace.h"
#include "library/world/terragen/src/out/worlds.h"
#include "src/client/views/game/far/land/terrain.h"
#include "src/client/views/game/far/land/stands.h"
#include "library/world/terragen/src/base/progress.h"
#include "src/client/views/game/far/land/survey.h"
#include "src/server/world/generate/place/terra_flora.h"
#include "src/shared/map/map.h"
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
		return WorldCode::decode(horizon.code);
	const std::vector<terragen::BodyWorld> worlds =
			terragen::bodyWorlds(WorldCode::decode(horizon.code), atlas.body(planet::Atlas::HOME).params());
	if ((int)worlds.size() != atlas.bodies())
		throw BaseException("far: the atlas holds " + std::to_string(atlas.bodies()) + " bodies, the world code's system " +
				std::to_string(worlds.size()));
	return worlds.at(body).code;
}

Generator::Generator(const Horizon &horizon, const planet::Atlas &atlas, int body, const std::string &shapes) :
	m_horizon(horizon),
	m_world(terragen::worldFor(codeOf(horizon, atlas, body))),
	m_atlas(atlas),
	m_body(body),
	m_tiling(std::make_unique<Tiling>(atlas.body(body))),
	m_columns(std::make_unique<terra::Columns>(*m_world, horizon.content.blocks, horizon.water_level, m_atlas, body)),
	m_land(std::make_unique<terra::AtlasLand>(*m_columns, m_atlas)),
	m_forest(std::make_unique<flora::Forest>(m_world->code().seed_hash)),
	m_stands(std::make_unique<Stands>(Stands::Opts{ /*world*/ *m_world, /*atlas*/ m_atlas, /*body*/ body,
			/*tiling*/ *m_tiling, /*columns*/ *m_columns, /*forest*/ *m_forest, /*leaf*/ horizon.content.leaf, /*shapes*/ shapes }))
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

Cell Generator::column(s32 x, s32 z) const
{
	const terra::Column c = m_columns->at(x, z);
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

// Cells between those a tile's plants' kinds are chosen at (made): at level 0 a clump's narrower than twice it
// (flora's SCALES), coarser, each cell's a mix of many clumps anyway and a kind's region (hundreds of blocks) wider
constexpr s32 GROWN_EVERY = 4;
static_assert(TILE % GROWN_EVERY == 0);

// How closely a tile's land is surveyed (survey.h): what's filled stays within this many of its cells of the land
// (sprint 149: half a cell kept a level-0 tile within a few sixteenths of its columns on average)
constexpr float BUILT_WITHIN = 0.5f;
// Levels this fine read every cell: the near world's hand-over, built where the eye's slow (at a flight's speed it's
// coarser), and held to the world's own trunks (check:far)
constexpr s32 READ_WHOLE = 0;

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
								const terragen::Atlas::Cell cell = m_tiling->cell(key, i, j);
								return m_tiling->inGrid(key, cell) && atlas.exists(cell);
							},
				/* read */ [&](s32 i, s32 j) { return m_columns->atPlace(m_atlas.place(planet::Atlas::Cell(m_body, m_tiling->cell(key, i, j)))); },
				/* limit */ (float)key.cell() * BUILT_WITHIN,
				/* reading: a sketch's where its lines cross (at speed it's most of the work, and what's seen first is
				   its grain, not its detail: read on its lattice's midpoints too it cost twice as much, and the near
				   ground stood in for a third longer at 1 000 b/s; sprint 150); every cell of the near world's hand-over
				   (a block off there, a trunk stood off its ground) */
				how == Made::Sketched ? survey::Ask::Reading::Crossings
				: key.level <= READ_WHOLE ? survey::Ask::Reading::Every : survey::Ask::Reading::Changes });
	}();
	trace::count("Far tile: columns read [#]", (double)read.reads, trace::Fold::Sum);
	const std::vector<std::optional<terra::Column>> &columns = read.columns;
	// a sketch's trees as a coarser tile's, averaged (each tree stood was most of a fine tile's sketch)
	const bool averaged = key.level > Stands::STAMPED || how == Made::Sketched;
	const bool grows = m_world->code().processes.life && m_horizon.content.leaf != CONTENT_IGNORE;
	const auto growsOn = [](const terra::Column &c) { return !c.space && !c.water_above && !c.lava; };
	// the kinds of plant growing, chosen a cell in GROWN_EVERY each way and taken by the cells between: worked out
	// where the land's read, they were half a tile's time (sprint 149)
	struct Kind
	{
		bool known = false;
		u32 under = 0; // 0xRRGGBB: the undergrowth's leaves; none where none grows
		std::optional<Crown> crown;
	};
	std::vector<Kind> kinds(columns.size());
	const auto kindAt = [&](size_t k, const terragen::Cover &cover) -> const Kind & {
		Kind &kind = kinds[k];
		if (kind.known)
			return kind;
		kind.known = true;
		const terra::Column &c = *columns[k];
		const planet::Atlas::Spot spot = m_atlas.spotOf(planet::Atlas::Cell(m_body, m_tiling->cell(key, (s32)(k % (TILE + 2)) - 1, (s32)(k / (TILE + 2)) - 1)));
		kind.under = undergrowth(c, cover, spot.x, spot.z);
		if (averaged)
			kind.crown = crownOf(c, cover, spot.x, spot.z);
		return kind;
	};
	// (each read's cover: how thick it grows, cheap, a cell's own)
	std::vector<std::optional<terragen::Cover>> covers(columns.size());
	const auto coverAt = [&](size_t k) -> const terragen::Cover & {
		std::optional<terragen::Cover> &cover = covers[read.from[k]];
		if (!cover)
			cover = m_world->cover(columns[read.from[k]]->at, columns[read.from[k]]->ground);
		return *cover;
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
			// (the lattice's cells are every GROWN_EVERY from the rim's: TILE a multiple of it, a neighbour's the same)
			const size_t leader = (size_t)(j + 1 - (j + 1) % GROWN_EVERY) * (TILE + 2) + (size_t)(i + 1 - (i + 1) % GROWN_EVERY);
			const terragen::Cover &cover = coverAt(k);
			const Kind &kind = columns[leader] && growsOn(*columns[leader]) ? kindAt(leader, coverAt(leader)) : kindAt(k, cover);
			const u8 share = (u8)std::clamp(terragen::mul(cover.density, terra::GROUND_PLANTS) * 255 / terragen::ONE, 0, 255);
			if (kind.under != 0 && share > 0) {
				out.undergrowth = kind.under;
				out.undergrowth_share = share;
			}
			if (kind.crown)
				canopy(tile, i, j, *column, covering(*kind.crown, cover));
		}
	if (averaged)
		return tile;
	TF_ZONE("Far tile: stands");
	m_stands->into(tile, columns);
	return tile;
}

namespace {

const terragen::fix TREE_CHANCE = terragen::ONE * 85 / 100; // of a spot's, at full cover (terragen's cover: its tree roll)
const float SPOT_AREA = 25;                                 // blocks a tree spot stands for (terragen's SPOT_CELL²)
const float LATTICE = 0.25f; // how far crowns' cover is the lattice's (touching, none overlapping) over strewn at random's

} // namespace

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

std::pair<double, double> Generator::averagedAt(const terragen::Place &place, int32_t x, int32_t z) const
{
	const terra::Column c = m_columns->atPlace(place);
	if (c.space || c.water_above || c.lava)
		return { 0, 0 };
	const std::optional<Crowns> crowns = crownsAt(c, m_world->cover(c.at, c.ground), x, z);
	if (!crowns)
		return { 0, 0 };
	return { std::min(1.f, crowns->covered), crowns->covered >= 0.5f ? crowns->high + 1 : 0 };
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
std::optional<Generator::Crowns> Generator::crownsAt(const terra::Column &c, const terragen::Cover &cover, int32_t x, int32_t z) const
{
	const std::optional<Crown> crown = crownOf(c, cover, x, z);
	if (!crown)
		return std::nullopt;
	return covering(*crown, cover);
}

std::optional<Generator::Crown> Generator::crownOf(const terra::Column &c, const terragen::Cover &cover, int32_t x, int32_t z) const
{
	const std::optional<terra::Standing> tree = terra::treeAt(*m_forest, c, cover, x, z);
	if (!tree)
		return std::nullopt;
	const flora::Traits t = flora::traits(m_forest->all()[tree->lineage], terra::siteOf(c, cover, tree->layer));
	const Stands::Footprint f = m_stands->footprintOf(tree->lineage, (float)t.gene(flora::Gene::Height) / terragen::ONE);
	return Crown{ f.area, f.low, f.high, f.leaf };
}

Generator::Crowns Generator::covering(const Crown &crown, const terragen::Cover &cover)
{
	const float trees = (float)terragen::mul(cover.density, TREE_CHANCE) / terragen::ONE / SPOT_AREA;
	// (their spots a jittered lattice, crowns overlap less than strewn at random would, 1 − e^−covered: part the way to
	// the lattice's own, all of it covered till they touch; sprint 140's crowns, larger and mixed, showed the gap)
	const float laid = trees * (float)crown.area;
	const float covered = LATTICE * std::min(1.f, laid) + (1 - LATTICE) * (1 - std::exp(-laid));
	return Crowns{ covered, std::max(0.f, crown.low), std::max(crown.low, crown.high), crown.leaf };
}

// A voxel a cell across is the crowns' where they fill a FILLth of it (as Stands' voxels: the layer's share of its
// height, times the ground they cover); where they fill none, the ground shows them.
void Generator::canopy(Tile &tile, s32 i, s32 j, const terra::Column &c, const Crowns &crowns) const
{
	const s32 s = tile.key.cell();
	const float low = (float)(c.height + 1) + crowns.low - 0.5f, high = (float)(c.height + 1) + crowns.high + 0.5f;
	const u32 colour = crowns.leaf;
	bool any = false;
	for (s32 y = (s32)std::floor(low / s) * s; (float)y < high; y += s) {
		const float through = std::min(high, (float)(y + s)) - std::max(low, (float)y);
		if (y + s - 1 > c.height && crowns.covered * through / s * Stands::FILL >= 1) {
			tile.plants.push_back({ (s16)i, (s16)j, y, colour, PlantVoxel::Of::Crown });
			any = true;
		}
	}
	if (!any) {
		Cell &cell = tile.at(i, j);
		cell.crowns = colour;
		cell.canopy_share = (u8)std::lround(std::min(1.f, crowns.covered) * 255);
	}
}

// The plants under the trees from afar: too small for a voxel there, a shade of the ground (as much of it as they
// cover: the share of the columns the generator gives a plant, terra::standing's), their kind the one standing here.
u32 Generator::undergrowth(const terra::Column &c, const terragen::Cover &cover, int32_t x, int32_t z) const
{
	terragen::Cover under = cover;
	under.tree = false;
	under.roll = 0; // (one that grows here: its kind's what matters, not whether this column's)
	const std::optional<terra::Standing> plant = terra::standing(*m_forest, c, under, x, z);
	return plant ? m_forest->traitsOf(plant->id).colours.leaf : 0;
}

} // namespace far
