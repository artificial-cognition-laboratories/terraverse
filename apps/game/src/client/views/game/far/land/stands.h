// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/land/terrain.h"
#include "library/universe/worlds/gen/flora/floragen/graph/part.h"
#include <array>
#include <functional>
#include <future>
#include <map>
#include <tuple>
#include <mutex>

namespace far {

/*
	The far view's trees: the next rungs of the near plants' ladder. Every
	tree standing in a fine tile (terra::standing, as the generator plants
	it, at its place's planet::Atlas::Spot) is counted into the tile's voxels
	as its own voxels a block across (the near view's coarsest grain): a
	voxel a cell across is a plant's where enough of it is, so a tree from
	near to far is one tree, coarser. Past STAMPED a crown's under a cell and
	a forest's an average (Generator's canopy).
	Const and thread-safe: workers share one; a plant's shape is worked out
	once, by its id.
*/
class Stands
{
public:
	struct Opts
	{
		const terragen::World &world;
		const planet::Atlas &atlas;
		int body;
		const Tiling &tiling;
		const terra::Columns &columns;
		const flora::Forest &forest;
		content_t leaf; // what a canopy and a trunk are drawn as (a leaf, its colour its param2)
		std::string shapes; // where plants' shapes are kept between sessions; none: made each time
	};
	explicit Stands(Opts o) : o(o) {}

	// Tiles this fine or finer (level) are stamped tree by tree. (A level-3 tile's every block visited for its trees
	// was over half its time, and its voxels are 8 blocks: a tree's a voxel or two, as its average makes it; sprint 149)
	static constexpr s32 STAMPED = 2;
	// How full of leaves a voxel coarser than a block is to be one, a FILLth (a quarter): crowns rarely fall on a
	// tile's grid, and at half a crown fell through it; near, a whole-block cell is a leaf where any leaf lands in it.
	static constexpr s32 FILL = 4;
	// Cells this wide or wider (blocks) stamp a tree's shape merged into their voxels once, its foot at its voxel's
	// middle, across and up (half a voxel off at most: a pixel or so there), turned and mirrored voxel by voxel; finer,
	// each of its block voxels is counted where it falls. Counted one by one, a level-3 tile's trees were 45 ms of it;
	// merged for each turn and rise as it fell, each merge was used six times, and merging was 93%; merged by tree, each
	// grew its own shape, 3 ms each (sprint 147). So a lineage's reference shape (grown at an even site, as the
	// canopy's footprintOf) scaled to the tree's height, in eighths (HEIGHT_STEPS) of the reference's. From a level-1
	// tile's 2 blocks: there too each tree grew its own shape, two thirds of the tile's first making (sprint 149).
	static constexpr s32 MERGED = 2;
	static constexpr s32 HEIGHT_STEPS = 8;
	// Its plants into a tile's voxels (Tile::plants): the trees, and at a block a cell what grows between them, as
	// their whole-block voxels counted into voxels a cell across.
	// `columns`: each cell's ((j + 1) · (TILE + 2) + i + 1, as Tile's cells), none where there's no land.
	void into(Tile &tile, const std::vector<std::optional<terra::Column>> &columns) const;

	// the green tones a plant's leaf is counted by (flora::Tone, past Bark)
	static constexpr int TONES = 4;
	// A tree's crown as the ground sees it: the columns it covers, and its leaves' mean lowest and highest (blocks
	// from its foot's floor); its leaves' colour.
	struct Footprint
	{
		s32 area;
		float low, high;
		// what its crown shows from above, its columns' top voxels: each green tone's share (Merged::Voxel::tones'),
		// coloured by each tree's own (seenColour): a kind in bloom read as bloom from afar, not its leaf alone
		std::array<float, TONES> seen;
	};
	// a tree's crown's colour from above: its footprint's tones in its own colours
	static u32 seenColour(const Footprint &f, const flora::Colours &c);
	Footprint footprintOf(uint32_t id) const;
	// A lineage's crown where it grows `height` blocks tall: its own grown once at an even site, scaled (its area as
	// the square). What a coarse tile averages: one voxel there is many trees, and growing each kind at each site
	// it meets across a continent was minutes of work.
	Footprint footprintOf(int lineage, float height) const;
	// Every tree lineage's reference shape grown and kept (a world's species, made once: they were an eighth of a
	// standing load, grown as tiles met them, sprint 151), on the machine's cores; `done` told each one finished
	void bake(const std::function<void()> &done) const;
	// How many bake() grows: the world's tree lineages
	size_t trees() const;

private:
	// A plant as whole-block voxels from its foot's floor (x and z from its middle), and its colours
	struct Shape
	{
		struct Voxel
		{
			s16 dx, dy, dz;
			bool wood;
			flora::Part part; // what shows there, as the near view colours it (flora::colourOf)
		};
		std::vector<Voxel> voxels;
		flora::Colours colours;
	};
	const Shape &shapeOf(uint32_t id, bool tree) const; // (a tree's wood the map's; a small plant's all drawn)
	// A lineage's reference tree `steps` HEIGHT_STEPSths of its height, in voxels `s` blocks across, its foot at a
	// voxel's middle: each voxel it reaches, how much of it is wood (by length: a trunk stays a block thick) and leaf
	// (by volume). Made once, kept. Its colours are each tree's own (Forest::traitsOf).
	struct Merged
	{
		struct Voxel
		{
			s16 di, dy, dj;
			s32 wood, leaf;
			// its leaf by what shows (flora::Part's tones, in its order: leaf, vein, bloom, fruit), coloured by each tree's own
			std::array<s32, TONES> tones;
		};
		std::vector<Voxel> voxels;
	};
	const Merged &mergedOf(int lineage, s32 s, s32 steps) const;
	// a tone's colour of a plant's (Merged::Voxel::tones)
	static u32 toneColour(int tone, const flora::Colours &c);
	// a / b, rounded down (a voxel's index)
	static int64_t down(int64_t a, int64_t b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
	float referenceHeight(int lineage) const; // blocks: its tree's at an even site
	bool isTree(int lineage) const;           // a canopy's or an understory's: stood at tree spots
	Shape made(uint32_t id, bool tree) const;
	std::optional<Shape> kept(uint32_t id, bool tree) const;
	void keep(uint32_t id, bool tree, const Shape &shape) const;
	// The way a tree on a slope faces (0..3: +i, +j, −i, −j), down it: `beside(k)` the ground's height that way
	// (sixteenths), none where there's none; mirrored, the other way
	static int downhill(const std::function<std::optional<s32>(int k)> &beside, bool mirror);

	Opts o;
	mutable std::mutex m_lock;
	mutable std::map<uint32_t, Shape> m_shapes; // (an id's always a tree or never: its lineage's layer)
	mutable std::map<uint32_t, std::shared_future<void>> m_growing; // ids a worker's growing: the rest wait on it
	mutable std::map<std::tuple<int, s32, s32>, Merged> m_merged; // by lineage, s and steps
	mutable std::map<int, std::pair<Footprint, float>> m_references; // by lineage: its crown at the even site, and its height there
};

} // namespace far
