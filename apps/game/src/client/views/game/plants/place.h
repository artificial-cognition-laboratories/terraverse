// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/world/blocks/around.h"
#include "src/client/views/game/plants/standing.h"
#include <vector>

class NodeDefManager;
namespace planet { class Atlas; }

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
	};
	explicit Place(Opts o) : o(o) {}

	// Its plants (each its foot in the block, and its sprig) as they stand; none where one's on an atlas's seam
	std::vector<Standing> block(v3s16 bp, const std::vector<std::pair<v3s16, sprig::Sprig>> &plants, const blocks::Around &around) const;

private:
	Opts o;
	std::optional<core::matrix4> frame(v3s16 foot) const;
	video::SColor lightOf(const blocks::Around &around, v3s16 foot, int up) const;
	float floorOf(const blocks::Around &around, v3s16 foot, const sprig::Sprig &s) const;
};

} // namespace plants
