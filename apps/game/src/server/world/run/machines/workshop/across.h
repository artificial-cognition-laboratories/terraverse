// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/physics/rigid/world.h"

namespace planet {
class Atlas;
}

namespace workshop {

/*
	A machine across a seam of the atlas (sprint 143): its root's left the grid it was in, so all
	of it's moved into the grid it's in now, as one, turned as that grid's turned, flying on as it
	was. The server's and a driver's client's copies each cross so, the same step.

	Returns the turn it was carried by (radians), or nothing if it's still in its grid (or the
	grid across isn't paged in yet: it's asked again next step, as a walker is).
*/
std::optional<double> across(const planet::Atlas &atlas, physics::World &world, physics::World::Id id, const v3d &was);

} // namespace workshop
