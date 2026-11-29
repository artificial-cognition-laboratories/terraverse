// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/land/terrain.h"
#include <map>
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

	// Tiles this fine or finer (level) are stamped tree by tree.
	static constexpr s32 STAMPED = 3;
	// How full of leaves a voxel coarser than a block is to be one, a FILLth (a quarter): crowns rarely fall on a
	// tile's grid, and at half a crown fell through it; near, a whole-block cell is a leaf where any leaf lands in it.
	static constexpr s32 FILL = 4;
	// Tiles this fine or finer read each tree's own column (its foot's height, exactly: the hand-over to the near
	// world); coarser, a tree stands on its cell's, a few blocks off at most.
	static constexpr s32 EXACT = 1;
	// Its plants into a tile's voxels (Tile::plants): the trees, and at a block a cell what grows between them, as
	// their whole-block voxels counted into voxels a cell across.
	// `columns`: each cell's ((j + 1) · (TILE + 2) + i + 1, as Tile's cells), none where there's no land.
	void into(Tile &tile, const std::vector<std::optional<terra::Column>> &columns) const;

	// A tree's crown as the ground sees it: the columns it covers, and its leaves' mean lowest and highest (blocks
	// from its foot's floor); its leaves' colour.
	struct Footprint
	{
		s32 area;
		float low, high;
		u32 leaf; // 0xRRGGBB
	};
	Footprint footprintOf(uint32_t id) const;
	// A lineage's crown where it grows `height` blocks tall: its own grown once at an even site, scaled (its area as
	// the square). What a coarse tile averages: one voxel there is many trees, and growing each kind at each site
	// it meets across a continent was minutes of work.
	Footprint footprintOf(int lineage, float height) const;

private:
	// A plant as whole-block voxels from its foot's floor (x and z from its middle), and its colours
	struct Shape
	{
		struct Voxel
		{
			s16 dx, dy, dz;
			bool wood;
		};
		std::vector<Voxel> voxels;
		u32 bark, leaf; // 0xRRGGBB
	};
	const Shape &shapeOf(uint32_t id, bool tree) const; // (a tree's wood the map's; a small plant's all drawn)
	Shape made(uint32_t id, bool tree) const;
	std::optional<Shape> kept(uint32_t id, bool tree) const;
	void keep(uint32_t id, bool tree, const Shape &shape) const;
	int downhill(const terragen::Atlas::Cell &cell, bool mirror) const;

	Opts o;
	mutable std::mutex m_lock;
	mutable std::map<uint32_t, Shape> m_shapes; // (an id's always a tree or never: its lineage's layer)
	mutable std::map<int, std::pair<Footprint, float>> m_references; // by lineage: its crown at the even site, and its height there
};

} // namespace far
