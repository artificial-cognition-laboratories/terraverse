// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/plants/standing.h"
#include "src/shared/game/pointing/pointedthing.h"
#include <line3d.h>
#include <optional>

namespace plants {

class Catalogue;
class Found;

/*
	The small plant a player looks at (sprint 171): the shootline tried
	against the near plants' own meshes, so a bush is hit where its leaves
	are, not by the box round it. Pointed at, a plant is its foot node, the
	core:growth its sprig belongs to: digging it is the map's digging, and
	the server works out what it gives. Only small plants: a tree's crown
	isn't worked yet, and its wood is the map's.
*/
class Aim
{
public:
	struct Opts
	{
		const Found &found;
		const Catalogue &catalogue;
	};
	explicit Aim(Opts o) : o(o) {}

	struct Hit
	{
		PointedThing pointed; // its foot node, hit where the plant was
		aabb3f box;           // round it, from its foot node's centre (BS): its outline
	};
	// The nearest small plant along `shootline` (the map's coordinates, BS), if it's nearer than what the map's own ray
	// found (`found`: nothing, a node or an object)
	std::optional<Hit> along(const core::line3d<f32> &shootline, const PointedThing &found) const;

private:
	Opts o;
};

} // namespace plants
