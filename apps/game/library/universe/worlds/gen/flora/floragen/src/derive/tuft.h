// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/derive/mesh.h"
#include "library/universe/worlds/gen/flora/floragen/src/site/site.h"

/*
	A grass's tuft (sprint 170; boxed 2026-12-22): what a sward is drawn as,
	a few of them to a node, each filling its cell of the ground's quarter
	grid. Its blades rise from the voxel grid inside its footprint, square
	beams a voxel across, stepping out a voxel at a time as they lean but
	never past its footprint; its fertile stems stand to its full height,
	each with its head: a dense spike (a wheat's), or a spray of spikelets
	by its top (an oat's), as Spike says. Blades are leaf, heads fruit (the
	lineage's grain colour).

	Quads in blocks, x and z from the middle of its footprint and y up from
	the ground: inside the box asked for, always. Floats: it's only seen.
	`seed` says which of a lineage's tufts; `grain` its voxels to a block
	(16 near, 8 and 4 further off: fewer blades, the same box).
*/
namespace flora::tuft {

// Its box, blocks: how far across its square footprint is, and how tall it stands
struct Box
{
	float across = 1, height = 1;
};

mesh::Mesh build(const Traits &traits, uint32_t seed, int32_t grain, Box box);

} // namespace flora::tuft
