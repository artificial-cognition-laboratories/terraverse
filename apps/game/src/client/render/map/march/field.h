// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/base/irrlichttypes_bloated.h"
#include "src/shared/base/constants.h"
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
// the levels side by side in one texture: the finest at (0, 0), the rest down a column beside it (ground_march's too)
constexpr int ATLAS_W = SIDE + SIDE / 2, ATLAS_H = SIDE;
constexpr int LEVEL_AT[LEVELS][2] = { { 0, 0 }, { SIDE, 0 }, { SIDE, SIDE / 2 }, { SIDE + SIDE / 4, SIDE / 2 },
	{ SIDE + SIDE / 4 + SIDE / 8, SIDE / 2 } };
// beside them, a texel a node (MAP_BLOCKSIZE²): the highest top + 1 of every level's columns in it (0: none held), so a
// ray passing over a node crosses it in one step, not a step a column (ground_march's NODE_MOST)
constexpr int NODE_MOST_AT[2] = { SIDE, SIDE / 2 + SIDE / 4 };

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
	// foot, sixteenths over the block's floor (its lowest node's base); and each node's highest at NODE_MOST_AT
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
	std::optional<core::matrix4> place() const;
	Opts o;
};

} // namespace march
