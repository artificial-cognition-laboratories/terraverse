// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/land/terrain.h"
#include "src/server/world/generate/land/terra_column.h"
#include <functional>
#include <optional>
#include <vector>

namespace far {

/*
	A tile's land read where it changes and filled between (sprint 149). Its columns are read on lines every STEP
	cells, and each stretch of a line, and each rectangle between them, has its middle read: where that's what its
	ends (or its edges) make it, within `limit` blocks and as wet or dry, what's between is filled from them; where
	it isn't (a hill, a hollow, a step, a shore, a river across it) it's read finer, down to every cell. A filled
	cell's height comes from its edges (a Coons patch, so detail read along them carries in), its water, materials
	and place from the nearest read. Smooth ground is read about a cell in four each way; rivers, cliffs and coasts
	every cell.

	The cells either side of each edge (its own, and the rim past it) are decided along their lines alone, from the
	same reads on them, so the neighbour whose cells and rim they also are decides them the same: tiles meet without
	a step or a gap.
*/
namespace survey {

// Cells between the first reads, each way
constexpr s32 STEP = 8;

struct Ask
{
	// cell (i, j), −1..TILE each: whether there's land there to read (cheap: no column read)
	std::function<bool(s32 i, s32 j)> land;
	// its column, read (only asked where there's land)
	std::function<terra::Column(s32 i, s32 j)> read;
	float limit; // blocks: tops further apart than this are read between
	// read where the land changes; only where its lines cross (every STEP cells, and where land ends: a sketch's, its
	// grain its own level's, its land as smooth as a coarser's); or every cell (the near world's hand-over: exactly
	// its land)
	enum class Reading { Changes, Crossings, Every } reading = Reading::Changes;
};

struct Read
{
	// (TILE + 2)², by Tile::at's order: each cell's column, read or filled; none where there's no land
	std::vector<std::optional<terra::Column>> columns;
	// the same: the cell each was read at, or takes its materials, water and place from (its nearest read); its own
	// where it was read
	std::vector<u32> from;
	size_t reads = 0; // how many were read
};

Read of(const Ask &ask);

} // namespace survey
} // namespace far
