// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once
#include <array>

#include "library/platform/base/irrlichttypes_bloated.h"
#include "src/engine/platform/base/constants.h"
#include <SColor.h>
#include <functional>
#include <matrix4.h>
#include <optional>
#include <vector>

namespace ground { struct Top; }
namespace video { class ITexture; }
struct MeshMakeData;

namespace march {

// a block's columns across: a sixteenth each (ground::STEPS a node)
constexpr int STEPS = 16;
constexpr int SIDE = MAP_BLOCKSIZE * STEPS;
// how high a column may stand over its block's floor, sixteenths: its top node's, and up to a node into the next
constexpr int HIGHEST = (MAP_BLOCKSIZE + 1) * STEPS;
// its levels of detail: level k's voxel 2^k sixteenths (the mesher's coarsen), a sixteenth to a node
constexpr int LEVELS = 5;
// a block's box, cut in squares of PART sixteenths a side (4 nodes), each drawn only as tall as its own ground: one
// box for the block marched the air over its low corners, and missed (half its pixels, 2026-12-21)
constexpr int PART = 4 * STEPS;
constexpr int PARTS = SIDE / PART;
// the levels side by side in one texture: the finest at (0, 0), the rest down a column beside it (ground_march's too)
constexpr int ATLAS_W = SIDE + SIDE / 2, ATLAS_H = SIDE;
constexpr int LEVEL_AT[LEVELS][2] = { { 0, 0 }, { SIDE, 0 }, { SIDE, SIDE / 2 }, { SIDE + SIDE / 4, SIDE / 2 },
	{ SIDE + SIDE / 4 + SIDE / 8, SIDE / 2 } };
// beside them, a texel a node (MAP_BLOCKSIZE²): the highest top + 1 of every level's columns in it (0: none held), so a
// ray passing over a node crosses it in one step, not a step a column (ground_march's NODE_MOST)
constexpr int NODE_MOST_AT[2] = { SIDE, SIDE / 2 + SIDE / 4 };
// and under it, the same over bigger squares of nodes: 2, 4 and 8 a side (MOST_LEVELS), so a ray high over the ground
// crosses a quarter of the block in one step (ground_march's mostAt)
constexpr int MOST_LEVELS = 3;
constexpr int MOST_AT[MOST_LEVELS][2] = { { SIDE, SIDE / 2 + SIDE / 4 + MAP_BLOCKSIZE + 4 },
	{ SIDE + MAP_BLOCKSIZE / 2, SIDE / 2 + SIDE / 4 + MAP_BLOCKSIZE + 4 },
	{ SIDE + MAP_BLOCKSIZE / 2 + MAP_BLOCKSIZE / 4, SIDE / 2 + SIDE / 4 + MAP_BLOCKSIZE + 4 } };
// and beside that, a texel a node column, MEAN_RING more round the block (its neighbours' edges): its ground's mean
// top, sixteenths over the block's floor, as (top + MEAN_UNDER) · MEAN_STEPS + 1 (0: none). The slope its light
// follows (ground_march's nodeHeight), never its levels' rounded heights (a gentle slope's terraces a block high, a
// band of light at each), and at the block's edge the same as the block beside works out (a line at every edge)
constexpr int MEAN_RING = 2, MEAN_W = MAP_BLOCKSIZE + 2 * MEAN_RING;
constexpr int MEAN_AT[2] = { SIDE + MAP_BLOCKSIZE, SIDE / 2 + SIDE / 4 };
constexpr int MEAN_STEPS = 16, MEAN_UNDER = 2 * SIDE;

/*
	A block's natural ground as its columns' heights (sprint 135), for the GPU
	to draw by marching each pixel's ray across them (ground_march): what the
	mesher drew as tops and risers, ~38 000 quads a slope's block. Made on a
	mesh thread beside the block's mesh; the mesher leaves out the tops of
	the nodes it holds (`taken`). Each column a sixteenth: its top, and how
	low its sides go (no lower than its own node's floor: under that is the
	node below, meshed); the tile its top and sides wear, as layers of one
	array texture (a block whose ground wears tiles of two isn't held: meshed
	as before); and the light over its node.
*/
struct Field
{
	// ATLAS_W × ATLAS_H, x fastest, each level at LEVEL_AT: two each, the top + 1 (0: none held) and the sides'
	// foot, sixteenths over the block's floor (its lowest node's base): its own, or lower where a coarser level's
	// column over it has a lower one (a neighbour drawn at that level, or slid to it, may stand that low: worked out
	// here once, not by every ray at every step); and each node's highest at NODE_MOST_AT, bigger squares' at MOST_AT
	std::vector<u16> heights;
	// the same: four each, the top's layer and the sides' (16 bits each, low byte first)
	std::vector<u8> looks;
	// a node column each (MAP_BLOCKSIZE²): the light over its top node, as the mesher's vertices carry it
	std::vector<video::SColor> light;
	// the array texture its tiles are layers of
	video::ITexture *tiles = nullptr;
	// the block's flat space (BS, node 0's middle at 0) to where its mesh is drawn (on a planet: its chart's)
	core::matrix4 place;
	// MAP_BLOCKSIZE³, x fastest: the nodes whose tops it holds (the mesher leaves them out)
	std::vector<bool> taken;
	// how low its sides go and how high its tops stand, every level's (sixteenths over the block's floor): the box it's
	// drawn in, only so tall (a ray through the air over it is never stepped)
	u16 low = 0, high = HIGHEST;
	// each part's, x fastest (both 0: no ground in it)
	std::array<std::array<u16, 2>, PARTS * PARTS> parts{};
};

/*
	Making a block's Field from its smoothed ground, on a mesh thread. Each
	column's top is the highest surface of the nodes over it in the block; a
	node is held only if every column of its surface is (a cave's floor
	under ground in the same block isn't: meshed). Every level's made, so
	the shader picks one by distance and the block's never made again for it.
*/
class Builder
{
public:
	struct Opts
	{
		MeshMakeData &data;
		std::function<const ground::Top *(v3s16)> top;     // a node's smoothed ground (absolute), none if not
		std::function<video::SColor(v3s16, int)> light;    // the light over a node's ground (absolute; its top's slice)
	};
	explicit Builder(Opts o) : o(o) {}

	// None if it holds nothing, or can't (tiles of two arrays, a seam's block)
	std::optional<Field> build();

private:
	bool tiles(v3s16 p, Field &field, u16 &top, u16 &side) const;
	// a node column's ground's mean top (its topmost top in the block's height; sixteenths over its floor): any column,
	// in the block or beside it
	std::optional<float> meanTop(s16 x, s16 z) const;
	std::optional<core::matrix4> place() const;
	Opts o;
};

} // namespace march
