// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <vector>

namespace far {

/*
	A smooth tile's corners as its shader reads them (sprint 166, 167), worked
	out on the tile's worker: its shape doesn't change till it's rebuilt, so
	whatever follows from it alone is the worker's, never the frame's. Two
	texels a corner, (TILE + 1)² of them, j · (TILE + 1) + i:
	  first:  its height (Relief::smooth), and its way out (the planet's frame, as the corners')
	  second: its horizon, the land's highest over its level in eight ways round it (HORIZON_WAYS, from +i
	          anticlockwise to +j), a byte each (0..255 for 0..90°), three to a float (a float's exact to 24 bits);
	          and how open it is to the sky, the land round it over its own slope (0..1)
*/
namespace smooth {

// how far its horizon's looked for, cells (within the tile: past its edge it's open)
constexpr int REACH = 16;
// the eight ways, (di, dj) in the tile's grid
constexpr int HORIZON_WAYS[8][2] = { { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -1, -1 }, { 0, -1 }, { 1, -1 } };

// heights: Relief::smooth; corners: Tiling::corners (six floats a corner: where, and a block up)
std::vector<float> texels(const std::vector<float> &heights, const std::vector<float> &corners);

} // namespace smooth
} // namespace far
