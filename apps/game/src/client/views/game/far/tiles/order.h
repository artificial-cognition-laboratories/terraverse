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
	ancestors STANDS levels up that aren't built: something just coarse
	enough (Eye::stand_in) to stand in over its hole at once, so the ground
	near the eye is never empty while its own tiles are built. (Without them
	the only coarse land built was the roots, far too coarse to stand in near
	the eye, and the planet showed space there.)
*/
namespace order {

constexpr int STANDS = 2; // a parent and a grandparent: within Eye::stand_in's 4×

// `want`: what's wanted, by priority (lower first; the roots' below 0, kept as they are).
// What's built, in order: passing through (Eye::hurried), a preview of it (preview.h);
// with a limited stand-in (Eye::stand_in), it with each tile's unbuilt ancestors just
// before it (no higher than its region's roots: Tiling::top), each at the best priority
// of those it stands for; else it, sorted.
std::vector<std::pair<float, TileKey>> of(const std::vector<std::pair<float, TileKey>> &want,
		const Tiling &tiling, const Eye &eye, const std::function<bool(const TileKey &)> &ready);

} // namespace order

} // namespace far
