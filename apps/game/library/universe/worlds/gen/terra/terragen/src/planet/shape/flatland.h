// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/fixed/fixed.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/grid/grid.h"

/*
	A flat world (Relief::Flat): still a sphere, with its star, seasons and
	climate, but its land stands at one level all the way round, a few
	blocks over a sea that isn't there. The grid holds that level, so the
	climate is made over land with no oceans and no ranges; nothing wears it,
	nothing drains off it, and no volcano rises from it. The column stands at
	BLOCKS (ground()).
*/
namespace terragen::flatland {

// The land's top, blocks over the sea level
constexpr int32_t BLOCKS = 4;
// The same, as the grid's elevation (a block is 1/160 of a unit on land)
constexpr fix LEVEL = ratio(BLOCKS, 160);

// The land laid at the level, in place of the plates' (after crust::lay)
void lay(Grid &g);
// What erosion and the water would have made of it: the level unworn, dry,
// and no rivers (in place of wear and water::stand)
void still(Grid &g, const std::vector<fix> &rain);

} // namespace terragen::flatland
