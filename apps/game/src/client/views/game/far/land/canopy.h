// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <cstdint>
#include "library/universe/worlds/gen/terra/terragen/src/out/atlas.h"

namespace far {

/*
	A forest from afar, where a cell is wider than its trees (a tile coarser than Stands stamps; sprint 153): as the
	near world's seen from above, each cell under a crown or not. A cell is a canopy as often as crowns cover its
	ground, rolled on its first block (so a coarser cell rolls as the finer one at its corner does: the levels nest),
	its leaves the voxels of its size the layer's in, from the ground up to its top. Where the layer's under the
	ground's voxel (a cell much wider than a tree is tall) the crowns are a shade of its ground, as much as they cover.
*/
namespace canopy {

struct Seen
{
	int32_t from = 0, to = -1; // its leaves' voxels, their lowest blocks, `size` apart; none if to < from
	float shade = 0;       // else the share of its ground they shade (0..1)
	bool voxels() const { return to >= from; }
};

// A cell `size` blocks across whose ground's top block is `ground`, under crowns covering `covered` of the ground,
// their leaves `low`..`high` blocks over it; `roll` its own (0..1: rollOf)
Seen of(int32_t ground, float low, float high, float covered, int32_t size, float roll);

// A cell's roll, from its first block: the same at every level whose cell starts there
float rollOf(const terragen::Atlas::Cell &first);

} // namespace canopy
} // namespace far
