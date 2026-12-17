// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/plants/touch.h"

namespace plants {

class Catalogue;
class Found;

/*
	The big small plants a body can't walk through (sprint 171): a bush's
	middle, its stems, pushes a body out (a woody one firmly, a soft one a little: Made::firm); its leaves only bend round it
	(Touch). Soft: pushed a share of the way a frame, so walking into one is
	leant against, never a wall met.
*/
class Thicket
{
public:
	struct Opts
	{
		const Found &found;
		Catalogue &catalogue;
	};
	explicit Thicket(Opts o) : o(o) {}

	// How far `body` is into the middles of the plants round it: the way out, across (nodes); zero if it's in none
	v3f into(const Body &body) const;
	// The share of that a body's pushed a second (soft: it's leant against)
	static constexpr float RATE = 10;

private:
	Opts o;
};

} // namespace plants
