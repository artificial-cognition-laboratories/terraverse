// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/world/blocks/around.h"
#include "src/client/views/game/plants/standing.h"
#include "src/engine/runtime/sim/ground/ground.h"
#include <vector>

class NodeDefManager;
namespace planet { class Atlas; }
namespace flora { class Forests; }

namespace plants {

// From a plant's mesh (blocks from its foot's floor, before it's turned) to node units round its foot node's
// centre: mirrored, then turned a quarter at a time ((x, z) → (−z, x)), on its floor (nodes over its foot node's floor).
core::matrix4 standing(const sprig::Sprig &s, float floor);

/*
	A block's plants placed: where each stands in its block's mesh
	coordinates (on the planet, as the block's mesh is bent onto it), the
	ground under a small one, and its light. From the blocks round it, held
	(blocks::Around), never the map: a worker's (sprint 132).
*/
class Place
{
public:
	struct Opts
	{
		const NodeDefManager *ndef;
		const planet::Atlas *atlas; // the planet's (none off one: a block's own place)
		const flora::Forests *forests = nullptr; // a small plant's natural size, for its cell (none: as it grew, centred)
	};
	explicit Place(Opts o) : o(o) {}

	// Its plants as they stand; none where one's on an atlas's seam
	std::vector<Standing> block(v3s16 bp, const std::vector<Rooted> &plants, const blocks::Around &around) const;

	// What else stands on the ground reads as a plant does (a grass's tufts, sward::Lay, sprint 170):
	// A node's axes and corner on the planet, as its block's mesh is bent (none: on an atlas's seam); off a planet,
	// its place in its block, BS a node
	std::optional<core::matrix4> frame(v3s16 bp, v3s16 node) const;
	// The brightest of a few nodes up from `foot`, `up` nodes at most: as an object's light, encoded
	video::SColor lightOf(const blocks::Around &around, v3s16 foot, int up) const;
	// The ground as it's drawn on the node `under`, where it's natural ground smoothed (none: cut, or a whole block)
	std::optional<ground::Top> top(const blocks::Around &around, v3s16 under) const;

private:
	Opts o;
	float floorOf(const blocks::Around &around, v3s16 foot, const sprig::Sprig &s) const;
	// A small plant in its cell (cells.h), fitted to it, turned, on the ground at the cell's middle; a crown as it stands
	core::matrix4 stood(const blocks::Around &around, v3s16 foot, const sprig::Sprig &s, float &floor) const;
};

} // namespace plants
