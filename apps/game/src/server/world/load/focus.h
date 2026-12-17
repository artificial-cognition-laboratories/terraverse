// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Where emerge's work matters (sprint 141, phase 8): the players, where each is and
// where they'll be LEAD on. Emerge makes the queued block nearest a player's way
// ahead first, and drops one a player asked for that's out of every player's reach
// and that no one's asked for again in LINGER: asked again, it comes back. With no
// players, everything's kept, in the order it came.
#pragma once

#include "library/platform/base/irr_v3d.h"
#include <mutex>
#include <vector>

class ServerEnvironment;

class Focus
{
public:
	struct Eye
	{
		v3f at;       // nodes
		v3f velocity; // nodes a second
	};
	struct Opts
	{
		float lead;   // seconds: how far on a player's way is "ahead"
		float reach;  // nodes: past this from a player and their way ahead, a block's not theirs
		float linger; // seconds: a block not asked for again in this long is let go
	};
	explicit Focus(Opts o);

	// this step's players (the server's thread)
	void see(std::vector<Eye> eyes);

	// one moment's players, to rank a queue by (copied: emerge reads it under its own lock)
	struct View
	{
		std::vector<Eye> eyes;
		Opts opts;
		// smaller first: a block's centre's distance from the nearest player's way ahead,
		// and a quarter of how far along it (0 for all, with no players)
		float rank(v3s16 block) const;
		// out of every player's reach (never, with no players)
		bool beyond(v3s16 block) const;
	};
	View view() const;

	// the players of an environment, as eyes (their vehicle's velocity, riding one)
	static std::vector<Eye> playersOf(ServerEnvironment &env);

private:
	Opts m_opts;
	mutable std::mutex m_lock;
	std::vector<Eye> m_eyes;
};
