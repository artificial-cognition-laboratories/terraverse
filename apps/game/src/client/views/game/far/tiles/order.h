// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/land/terrain.h"
#include "src/client/views/game/far/tiles/tiling.h"
#include "src/client/views/game/far/tiles/tiles.h"
#include <functional>
#include <utility>
#include <vector>

namespace far {

/*
	The order tiles are built in. Nearest first, by blocks along the ground:
	ranked by distance in their own spans, every ring of detail came in at
	once, the land beside the eye last of all. And before each tile, its
	ancestors STANDS levels up that aren't built: something near its own
	detail to stand in over its hole at once, finer than the roots that
	stand in meanwhile.
*/
namespace order {

constexpr int STANDS = 2; // a parent and a grandparent: within 4× of the tile

// `want`: what's wanted, by priority (lower first; the roots' below 0, kept as they are).
// What's built, in order: passing through (Eye::hurried), a preview of it (preview.h);
// with stand_in above 0 (the game's), it with each tile's unbuilt ancestors just
// before it (no higher than its region's roots: Tiling::top), each at the best priority
// of those it stands for; else it, sorted.
std::vector<std::pair<float, TileKey>> of(const std::vector<std::pair<float, TileKey>> &want,
		const Tiling &tiling, const Eye &eye, const std::function<bool(const TileKey &)> &ready);

} // namespace order

} // namespace far
