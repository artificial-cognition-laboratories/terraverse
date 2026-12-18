// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/tiles/tiling.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"
#include <optional>

#include "src/server/world/generate/land/atlas_land.h"
#include "src/server/world/generate/land/terra_column.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include <map>
#include <memory>
#include <mutex>
#include <tuple>
#include <string>
#include <vector>

/*
	The far view's world: what lies beyond the loaded map blocks, as blocks.
	Not a picture of the land but the land itself at a lower resolution: each
	cell is a column (or 2ᵏ×2ᵏ columns) made of the blocks the generator
	would place there, decided by the generator's own rule
	(terra::Columns::node). So the far view and the real chunks can't
	disagree, and the seam between them is only a change of resolution.
	No client dependencies: built on worker threads, and in the unit tests.
*/
namespace far {


// The game's part of a planet's land: every block the generator places, by
// role, and a plant's leaves. The same for every world of the game (only
// their content ids are a server's).
struct Content
{
	terra::Blocks blocks;
	content_t leaf = CONTENT_IGNORE; // a plant's leaves (core:plant_leaf): a forest's canopy, its colour its param2
};

// What the server sends a client of a terra world (TOCLIENT_HORIZON): all
// the far view needs to build it. The world's part (its code and sea) and
// the game's.
struct Horizon
{
	std::string code;
	s16 water_level;
	Content content;
	// The generator's tuning its land is made with: a lab's (sprint 172), or
	// the build's. Never sent: a world's is always the build's own.
	std::shared_ptr<const terragen::tuning::Tuning> tuning = terragen::shippedTuning();
	// The world's plant species (sprint 176): its mods', sent with it; a planet viewed with no world, the game's
	// own as near as a viewer knows them (species::preview)
	std::shared_ptr<const flora::Table> species;

	terragen::WorldCode world() const { return terragen::WorldCode::decode(code, tuning); }
	// what's kept of its land is kept apart from the shipped tuning's by this ("" for the build's)
	std::string tuned() const { return terragen::tuned(*tuning); }
};


// What a column (or cell of columns) shows from afar.
struct Cell
{
	bool space;      // no cell of the planet here: nothing to draw
	s32 ground;      // the top solid block
	// sixteenths its ground stands over that block's face (−8..7: terra::Column::rise), as the near ground's field
	// runs through it (ground::corner)
	s8 rise = 0;
	MapNode top;     // that block
	// a cliff shows `top` down to top_end, `filler` down to filler_end, then `rock`
	s32 top_end, filler_end;
	MapNode filler, rock;
	s32 water;       // the liquid's surface, if above the ground
	MapNode liquid;
	// the plants under them, a shade of the ground: their colour, and how much of the ground they cover (0..255)
	u32 undergrowth = 0; // 0xRRGGBB
	u8 undergrowth_share = 0;
	// its crowns where they're lower than a voxel of its size (canopy::of: a tile far coarser than a tree), a shade
	// of its ground: as much of it as they cover (0..255), their leaves' colour (where they're higher they're its
	// voxels: Tile::plants)
	u8 canopy_share = 0;
	u32 leaf = 0; // 0xRRGGBB
};

// Cells per tile side. A tile at level k has cells 2ᵏ blocks wide.
constexpr s32 TILE = 32;

struct TileKey
{
	s32 level, x, z; // tile coordinates at its level
	s32 face = 0;    // on an atlas (far/tiling.h), the region: its grid in terragen::Atlas::grids
	s32 cell() const { return 1 << level; }
	s32 span() const { return TILE << level; }
	// its first block along x (0) or z (1) on its level's grid, as the shaders paint its trees by it (Cell::trees):
	// wrapped at a multiple of the tree spots' lattice (5 blocks) past any planet's grid, a float's exact
	float painted(int axis) const
	{
		constexpr s64 WRAP = (s64)5 << 20;
		return (float)((((s64)(axis == 0 ? x : z) * span()) % WRAP + WRAP) % WRAP);
	}
	bool operator==(const TileKey &o) const { return level == o.level && x == o.x && z == o.z && face == o.face; }
};

// A plant's voxel in a tile: a cube a cell across (2ᵏ blocks), its lowest block `y` (a multiple of the cell's size),
// its plant's colour. The near plants at the tile's resolution (far/land/stands).
struct PlantVoxel
{
	s16 i, j; // its cell (−1..TILE: the border's too, for the faces between tiles)
	s32 y;
	u32 colour; // 0xRRGGBB: its plant's own (as the near world draws it, not the nearest of a palette's)
	// a tree's wood (its trunk, a branch); a tree's crown (its leaves, green stems, flowers); the plants under them
	enum class Of : u8 { Wood, Crown, Under } of;
};

struct Tile
{
	TileKey key;
	// (TILE + 2)² cells: one of border on every side, for the faces between tiles
	std::vector<Cell> cells;
	// its plants as voxels: in its finer levels (Stands::STAMPED) each plant's, coarser their average
	std::vector<PlantVoxel> plants;
	const Cell &at(s32 i, s32 j) const { return cells[(size_t)(j + 1) * (TILE + 2) + (i + 1)]; }
	Cell &at(s32 i, s32 j) { return cells[(size_t)(j + 1) * (TILE + 2) + (i + 1)]; }
};

// A body's world code: the horizon's is the home's, another's found from it (its system's)
terragen::WorldCode codeOf(const Horizon &horizon, const planet::Atlas &atlas, int body);

/*
	Builds tiles of one body of a planet. Const and thread-safe: workers
	share one. Each cell is the column of the atlas cell it stands for.
*/
class Generator
{
public:
	// One body of an atlas world: its tiles are its regions' (far/tiling.h),
	// each cell the column the generator builds in the atlas cell it stands for
	// `shapes`: where its plants' shapes are kept between sessions (beside its kept tiles); none, made each time.
	Generator(const Horizon &horizon, const planet::Atlas &atlas, int body, const std::string &shapes = {});
	~Generator();

	const Horizon &horizon() const { return m_horizon; }
	const terragen::World &world() const { return *m_world; }

	Tile build(const TileKey &key) const;
	// A rough tile, built in a fraction of the time: its land surveyed more
	// loosely (survey.h), its trees averaged as a coarser tile's. It stands in
	// till the tile itself is built.
	Tile sketch(const TileKey &key) const;
	// The world's plant species made once, before any tile needs them (Stands::bake): told to the world's making as
	// its step "plants' shapes", each kept from another session or grown now. (Rivers aren't baked here: kept as
	// they're first visited, Streams::made; the whole planet's coarse levels made ahead saved a first visit 3%,
	// for 11 s and 30 000 files at radius 100k: sprint 151)
	void bake() const;

	// The top solid block of an atlas cell's column, or the liquid's surface if that's higher.
	s32 surfaceAt(const planet::Atlas::Cell &cell) const;
	// The top solid block of an atlas cell's column, under any liquid.
	s32 groundAt(const planet::Atlas::Cell &cell) const;

	// The storage column at (x, z) (throws for seam).
	Cell column(s32 x, s32 z) const;
	// What the column at a place on the body shows from afar (as a tile's cell
	// there would; planetarium/globe.h)
	Cell seenAt(const terragen::Place &place) const;
	// What the finest tile shows at an atlas cell of its body, its trees and all (the far view's hand-over to the
	// near world: check:far holds it to the generator's). Its tiles are built once each.
	struct Finest
	{
		Cell cell;
		bool trunk;  // wood stands on its ground
		s32 crown;   // its highest leaf over its ground; 0 none
	};
	Finest finest(const terragen::Atlas::Cell &cell) const;
	// How thick its plants grow at a place (0..1: terragen's cover there).
	double coverAt(const terragen::Place &place) const;
	// The trees a block the far view's average counts at a place (Generator::canopy's: a spot's chance of one, where a
	// tree grows), for check:far to hold to the trees the generator stands.
	double treesAt(const terragen::Place &place, int32_t x, int32_t z) const;
	// A plant's site on the storage column (x, z), as the generator grows that layer's there (sprint 176: /plant);
	// none on water, lava or a seam
	std::optional<flora::Site> siteAt(s32 x, s32 z, flora::Forest::Layer layer) const;
	// Its forest's seed: what a plant's sprig names its world by (sprig::Sprig::forest)
	uint32_t seed() const;
	// What the average makes of a place, as a cell of one block: the share crowns cover, and its canopy's top over the
	// ground (0 none).
	std::pair<double, double> averagedAt(const terragen::Place &place, int32_t x, int32_t z) const;

	// The planet's cells as the generator fills them.
	const terra::AtlasLand &land() const { return *m_land; }

private:
	enum class Made { Built, Sketched };
	Tile made(const TileKey &key, Made how) const;
	// A forest's crowns over a cell, averaged (a tile coarser than Stands stamps): the share of the ground they
	// cover, their layer (blocks over the ground), their colour
	struct Crowns
	{
		float covered, low, high;
		u32 leaf; // 0xRRGGBB
	};
	// (the trees' crowns standing there, mixed (Kinds): their area a tree, layer and colour)
	struct Crown
	{
		float area;
		float low, high;
		u32 leaf; // 0xRRGGBB
	};
	static Crowns covering(const Crown &crown, const terragen::Cover &cover);
	Horizon m_horizon;
	std::shared_ptr<const terragen::World> m_world; // (terragen::worldFor: the game's own, in one process)
	planet::Atlas m_atlas;
	int m_body; // the atlas's body drawn
	// A storage column's column: the one at its place on the body (nothing for seam; throws for another body's)
	terra::Column storageColumn(s32 x, s32 z) const;
	std::unique_ptr<Tiling> m_tiling;
	std::unique_ptr<terra::Columns> m_columns;
	std::unique_ptr<terra::AtlasLand> m_land;
	std::unique_ptr<flora::Forest> m_forest; // its plants, as the generator chooses them (terra::standing)
	std::unique_ptr<class Stands> m_stands;  // its trees, stamped into the finer tiles
	std::unique_ptr<class Kinds> m_kinds;    // what grows over a cell, mixed: its colours, its crowns averaged
	mutable std::mutex m_finest_lock;
	mutable std::map<std::tuple<s32, s32, s32>, Tile> m_finest; // finest(): the tiles built, by face, x, z
};

} // namespace far
