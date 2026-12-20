// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/game/breaking/hit.h"

namespace engine { struct World; }

namespace breaking {

/*
	Hits told (sprint 155): what a strike took out of the map, told (World::people.struck) to the players near enough to see its
	chips fly (TOCLIENT_HIT). Whatever took it (an axe's bite, later a bullet, a blast) has already changed
	the map; this only tells.
*/
class Hits
{
public:
	struct Opts
	{
		engine::World &world;
	};
	explicit Hits(Opts o) : o(o) {}

	static constexpr float SEEN = 64; // nodes: further off, a hit's chips are too small to matter

	void tell(const Hit &hit);

private:
	Opts o;
};

} // namespace breaking
