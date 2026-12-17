// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/derive/mesh.h"
#include "library/universe/worlds/gen/flora/floragen/src/site/site.h"

/*
	A grass's tuft (sprint 170): what a sward is drawn as, a few of them to a
	node. Its blades arch out from its foot, square beams a voxel across, and
	its fertile stems stand over them, each with its head: a dense spike (a
	wheat's), the same bristled with awns (a barley's), or an open spray of
	hanging spikelets (an oat's), as Spike, Awns and Hang say. Blades are
	leaf, heads fruit (the lineage's grain colour).

	Quads in blocks, x and z from the tuft's foot and y up from the ground,
	its tallest head at the traits' Height. Floats: it's only seen. `seed`
	says which of a lineage's few tufts; `grain` its voxels to a block (16
	near, 8 and 4 further off: fewer blades, fewer segments, the same size).
*/
namespace flora::tuft {

mesh::Mesh build(const Traits &traits, uint32_t seed, int32_t grain);

} // namespace flora::tuft
