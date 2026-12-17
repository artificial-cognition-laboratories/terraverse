// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

namespace flora {

/*
	The ground round a plant's foot (sprint 173): each column's height, in sixteenths of a block from the floor of the
	foot's node, out `reach` columns each way. A plant grows to it: its stems stand down to the lowest ground under
	their foot, its roots run to where it is, and nothing grows into it. Flat (reach 0) is what a plant grew on before
	there was ground, and grows the same: the world's plants are flat until the generator hands its land in.
*/
struct Ground
{
	int32_t reach = 0;
	std::vector<int32_t> heights{ 0 }; // (2·reach + 1)², by z then x (column (x, z) at (z + reach)·side + x + reach)

	// A column's height, sixteenths; past the edge, the nearest edge column's
	int32_t at(int32_t x, int32_t z) const
	{
		const int32_t side = 2 * reach + 1;
		x = std::clamp(x, -reach, reach) + reach;
		z = std::clamp(z, -reach, reach) + reach;
		return heights[(size_t)(z * side + x)];
	}
	bool flat() const
	{
		return std::all_of(heights.begin(), heights.end(), [](int32_t h) { return h == 0; });
	}
};

} // namespace flora
