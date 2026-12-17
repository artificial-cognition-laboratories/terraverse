// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/derive/cell_map.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/mesh.h"
#include <array>
#include <vector>

/*
	How much sky a plant's faces see past the plant itself (sprint 159): each
	quad's corners darkened by the plant's own cells over them, so a crown is
	lit on its top and dark under and in it, not one colour all over (the
	map's light is one for the whole plant: plants/place.cpp). Its leaves let
	light through by depth, as foliage does. Floats: what's seen.
*/
namespace flora::mesh::shade {

// The plant's cells, as the faces were made from them: a cell `size` blocks, cell 0's low corner at `origin`
struct Laid
{
	const CellMap<Part> &cells;
	float size;
	std::array<float, 3> origin;
};

// Each quad's corners' `shade`, from the cells over them
void apply(std::vector<Quad> &quads, const Laid &laid);

} // namespace flora::mesh::shade
