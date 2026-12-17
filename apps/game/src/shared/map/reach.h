// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <vector>

/*
	Where a player will be (sprint 145, phase 1): the map blocks along their way, from where
	they are to SECONDS on, a tube ACROSS blocks either side and from BELOW to ABOVE blocks
	round the way's height, in the order they'll be reached. What the server generates and
	sends first, before the shells round them: at speed, the shells grow too slowly to keep
	ahead. Walking, the way is short and the shells do it all.

	In the map's own block grid: on an atlas the way runs on across a seam in the tile it's
	in, and the shells (which follow seams) cover what's past it.
*/
class Reach
{
public:
	struct Opts
	{
		float seconds; // how far on, in time
		float most;    // and at most, nodes (what the generate distance allows)
		int across;    // blocks either side of the way
		int below, above; // blocks under and over the way's
	};
	explicit Reach(Opts o);

	struct Block
	{
		v3s16 pos;
		float when; // seconds until it's reached
	};
	// The blocks on a way, soonest first. `at` in nodes, `velocity` in nodes a second.
	std::vector<Block> along(v3f at, v3f velocity) const;

private:
	Opts o;
};
