// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/tiles/tiling.h"

namespace far {

// Blocks: how far a tile's land can stand off the sea (its peaks, its
// trees): whether any of it is past the near world's range, and how far
// past the eye's horizon a peak still shows.
constexpr double RELIEF = 256;

/*
	What tiles are chosen for: a point of view on the planet. Anything that
	looks at the planet makes one: the player's camera (far::View), the
	Planetarium's. In blocks.
*/
struct Eye
{
	Tiling::Vec at;   // the eye's point over the sea, from the planet's centre
	float altitude;  // above the sea: counts toward how far a tile is seen
	float cut;       // the near world's range (blocks; 0 none): tiles are finest from the eye out to it
	float range;     // farther than this along the ground, nothing is drawn
	float split;     // a tile splits while nearer than this many of its spans past the cut
	bool keep_fine = false; // what isn't built yet shows a coarser tile behind the rest (behind()), not instead of it
	// How much further out each coarser level is held than its cells' size on screen alone would have it: a level-k
	// tile splits nearer than split · hold^k. 1: cells the same few pixels to the horizon; above, they shrink on screen
	// as they go, the far land sharper than the near rule would draw it (far_detail_hold; sprint 153)
	float hold = 1;
	// passing through: zooming fast, what's chosen now is gone in a moment.
	// Only a coarse preview of it's built meanwhile (tiles/preview.h; what's
	// held still draws); the rest once it's slowed (the Planetarium's zoom:
	// planetarium/zooming.h)
	bool hurried = false;
	// How the stand-ins are built (order.h): above 0, by blocks from the eye, each
	// tile's few unbuilt ancestors just before it (the game's); 0, coarse before
	// fine everywhere (the Planetarium's zoom). And how coarse one may be (fits):
	// above 0, within this many times what the eye would draw there, or half its
	// distance from the eye, whichever's wider (a coarse cell near the eye, at a
	// hill top's height, stood as a slab against the sky; far out, anything built
	// stands in, so the globe has no holes); 0, any.
	float stand_in = 4;
	// coming down (the Planetarium zooming in): the next level's built ahead
	// of tiles near splitting, after all that's needed now (Tiles: AHEAD)
	bool ahead = false;
	Tiling::Vec heading{ 0, 0, 0 }; // unit, or none: which way it's moving, on the planet. What's ahead is built first
	// how fast (blocks a second): the faster, the more what's ahead comes before what's behind (Choice: LEAN)
	float speed = 0;
	// What it can see, if it knows: the way it looks, the screen's right and
	// up (unit, square to each other), and how far its edges are off the way
	// it looks (the tangents of half its width and height, margin and all). A
	// tile out of that is neither drawn nor split: it's off screen (the
	// Planetarium's camera, looking down at a patch of the ground)
	Tiling::Vec look{ 0, 0, 0 }, right{ 0, 0, 0 }, upward{ 0, 0, 0 };
	float wide = 0, high = 0; // 0: sees all round
};

// Detail by speed (sprint 148): moving faster than DETAIL_SPEED, a tile splits as much nearer as it's faster (its
// cells that many times wider on screen than voxel_pixels has them). At 500 blocks a second a block crosses the screen
// in milliseconds: there's no finer detail to see, and the finest levels were most of what flying wanted (each level's
// tiles wanted a second go as the speed over their span).
constexpr float DETAIL_SPEED = 150; // blocks a second
inline float splitAt(float split, float speed)
{
	return speed > DETAIL_SPEED ? split * DETAIL_SPEED / speed : split;
}

} // namespace far
