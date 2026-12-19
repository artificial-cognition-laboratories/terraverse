// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/platform/base/irrlichttypes.h"
#include "library/universe/worlds/sim/flora/plot/plot.h"
#include "src/engine/runtime/state/map/block/mapnode.h"
#include <array>
#include <vector>

namespace crops { class Crops; }

namespace spots {

/*
	The quarter grid's plants as a mesh draws them (sprint 171): each spot's
	plant at its stage, two crossed quads of its sprite, its width and height,
	turned a little by where it is so a field isn't a lattice. Values only:
	the mesh generator lights and lays them (MapblockMeshGenerator::drawSpots).
*/
struct Sprite
{
	v3s16 ground;      // the node of ground that keeps it (absolute)
	float x, z;        // its middle on that node's top, from its corner (0..1)
	content_t content; // its stage's sprite node
	// its two quads, BS, from its foot (on the ground, x and z at its middle), each corner as plantlike's are
	std::array<std::array<v3f, 4>, 2> quads;
};

// Every spot's sprite of these plots, now (game minutes)
std::vector<Sprite> of(const std::vector<std::pair<v3s16, plot::Plot>> &plots, const crops::Crops &crops, u32 now);

} // namespace spots
