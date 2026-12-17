// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/derive/mesh.h"
#include <array>
#include <cstdint>
#include "library/universe/worlds/gen/flora/floragen/src/derive/cell_map.h"
#include <vector>

namespace flora::mesh::shell {

/*
	A plant laid as voxels, drawn as its outside alone: what can't be seen
	is filled, and the faces left merged where they lie flat together.

	- Inside: a pocket no way out of is filled (the leaves behind leaves, all
	  their faces drawn though none could be seen). Exact: nothing seen
	  changes.
	- Gaps: a crack narrower than two cells is filled too, as the leaves'
	  voxels are at a sixteenth or a quarter of a block: from where a plant
	  is drawn that fine, a crack a cell wide reads as leaves anyway.
	- Faces of one part and one bone side by side in a plane are one quad
	  (they ride the same bone, so they bend as one).
*/
using Cells = CellMap<Part>;
using Riding = CellMap<int32_t>;

enum class Fill : uint8_t { Inside, Gaps };

struct Laid
{
	const Cells &cells;
	const Riding &riding; // each cell's bone (−1 none)
	float size;                            // a cell, blocks
	std::array<float, 3> origin;           // cell 0's low corner, blocks
	// each cell flecked (Quad::fleck: a hash of where it is), so faces side by side are merged only where their
	// flecks agree: a quarter more quads, so only where a cell's small enough to be seen as one (mesh.cpp: FLECKS_FROM)
	bool flecked = false;
};

std::vector<Quad> faces(const Laid &laid, Fill fill);

} // namespace flora::mesh::shell
