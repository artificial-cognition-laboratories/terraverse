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

// The unbuilt ancestors put before a tile: none (sprint 147: built, they were mostly never drawn); but its ancestor at
// `kept_from` (the coarse levels made ahead and kept on disk, order::forehand: read in microseconds), so what stands in
// over its hole meanwhile is that, not a root (sprint 148: flying at 1 000 b/s, roots' cells of 1 024 blocks stood in
// near the eye, the levels made ahead on disk unread)
constexpr int STANDS = 0;

// `want`: what's wanted, by priority (lower first; the roots' below 0, kept as they are).
// What's built, in order: passing through (Eye::hurried), a preview of it (preview.h);
// with stand_in above 0 (the game's), it with each tile's unbuilt ancestors just
// before it (no higher than its region's roots: Tiling::top), each at the best priority
// of those it stands for; else it, sorted.
std::vector<std::pair<float, TileKey>> of(const std::vector<std::pair<float, TileKey>> &want,
		const Tiling &tiling, const Eye &eye, const std::function<bool(const TileKey &)> &ready, s32 kept_from = INT32_MAX);

// The coarse levels a world's far view makes in the background, once (sprint 147: kept on disk, so the whole planet's
// there to stand in from the first look anywhere): every tile from level FOREHAND up within the tiling, coarsest
// first; on a planet whose level FOREHAND alone is past FOREHAND_MOST tiles, from the first level up that isn't.
constexpr s32 FOREHAND = 6;
constexpr size_t FOREHAND_MOST = 20000; // ~46 MB kept, at ~2.3 KB a tile
std::vector<TileKey> forehand(const Tiling &tiling);
} // namespace order

} // namespace far
