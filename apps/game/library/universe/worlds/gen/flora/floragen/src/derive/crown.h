// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/graph/graph.h"
#include <vector>

/*
	A tree's leaves as the map holds them (2026-12-24: leaves are blocks, broken and placed as any): quarter blocks of
	leaf, each filled where enough of its leaves' voxels fall in it (a sheet's share, as the drawn crown coarsens, so a
	leaf's tip never fills a whole cell), a share left out as gaps to see through. Fixed point: it's the world's land.
*/
namespace flora {

constexpr int32_t CROWN_GRAIN = 4; // its cells to a block
// A cell, in quarters: x and z from its foot node's middle (cell k spans [k, k + 1) quarters from it), y from its floor;
// as it grew, unturned
struct CrownCell
{
	int16_t x, y, z;
	bool operator<(const CrownCell &o) const { return y != o.y ? y < o.y : z != o.z ? z < o.z : x < o.x; }
	bool operator==(const CrownCell &o) const { return x == o.x && y == o.y && z == o.z; }
};
// Its cells, sorted (by y, z, x)
std::vector<CrownCell> crown(const Graph &graph);

} // namespace flora
