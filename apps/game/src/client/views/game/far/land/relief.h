// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/land/terrain.h"
#include <vector>

namespace far {

class Palette;

/*
	A far tile as the GPU marches it (sprint 146), as the near ground's Field
	(render/map/march/field.h) is a block's: each cell's height and colours, at
	every level of detail, so each pixel picks its own by distance. Its levels
	are the near ground's rule: each a half of the one before, its heights the
	mean of the four under it rounded to its voxel's size, so a voxel is the
	same cube near or far. Water stands at its own level, never rounded.
*/
struct Relief
{
	// levels: TILE cells a side, then half, down to one
	static constexpr int LEVELS = 6;
	static_assert(TILE >> (LEVELS - 1) == 1);
	// the levels side by side in one texture, as the near Field's: the finest at (0, 0), the rest down a column beside it
	static constexpr int WIDE = TILE + TILE / 2, HIGH = TILE;
	// where level k's cell (0, 0) is in it
	static constexpr int at(int k, int axis) { return k == 0 ? 0 : axis == 0 ? TILE + (k > 1 ? TILE / 2 - (TILE >> (k - 1)) : 0) : (k > 1 ? TILE / 2 : 0); }
	static size_t texel(int k, int i, int j) { return (size_t)(at(k, 1) + j) * WIDE + at(k, 0) + i; }

	TileKey key;
	// WIDE × HIGH, x fastest. The top a cell stands to, blocks over the sea's datum (its ground's, or its water's
	// surface where that's over it); NO where the tile has no cell (a seam's other side).
	std::vector<float> heights;
	// the same: what its top shows from above (its ground and plants, or its water over them), and its sides
	// (0xAARRGGBB, opaque)
	std::vector<u32> tops, sides;
	// the same: a wet cell's water over its ground (blocks; its four's mean, coarser), what the far water's drawn by
	// (water.glsl, sprint 169); DRY where it's not wet
	std::vector<float> deep;
	static constexpr float DRY = -1;
	// the finest level's blocks, a cell's top (its liquid where that's over it), TILE × TILE by j · TILE + i: the
	// grain it wears (far/grain.h); CONTENT_IGNORE where there's no cell
	std::vector<u16> blocks;
	// the finest level's plants as the shaders paint them (paintedPlants)
	std::vector<float> plants;
	// the finest level's neighbours past each edge, TILE each: east (i = TILE), west (i = −1), north (j = TILE),
	// south (j = −1), by the cell along it; as `heights`, NO where there's none
	std::vector<float> rim;
	// its finest cells' corners as a smooth surface stands them (sprint 166), (TILE + 1)² by j · (TILE + 1) + i: the
	// mean of the four cells' ground round each, unrounded, or their water's surface where any's wet (the sea flat,
	// the shore down to it); NO where none of the four's there
	std::vector<float> smooth;
	float low = 0, high = 0; // its lowest and highest top, every level's: the box it's marched in
	static constexpr float NO = -1e9f;
};

// A built tile's relief.
Relief relief(const Tile &tile, const Palette &palette);
// Its finest cells' plants smaller than its voxels as the shaders paint them, a plant on a block or none
// (far_globe_shader, planet_lit_shader): TILE × TILE by j · TILE + i, four floats a cell: the share of its blocks
// they cover (its undergrowth and crowns too low for a voxel, Cell::canopy_share), their colour (0xRRGGBB, a
// float's exact), its crown voxels' span over its ground (blocks, bottom + top · CROWN_SPAN + 1; 0 none: the
// shadows they cast and the sky they take, sprint 167), and 1 if the cell's there. What a tile drawn without its relief (the Planetarium's) paints by too.
std::vector<float> paintedPlants(const Tile &tile);
inline constexpr s32 CROWN_SPAN = 1024;

} // namespace far
