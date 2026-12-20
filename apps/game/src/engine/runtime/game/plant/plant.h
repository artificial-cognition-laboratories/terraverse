// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <optional>
#include <string>

namespace engine { struct World; }

/*
	One of the world's plant species grown by hand (sprint 176: /plant, an admin's, to try one in the world as it
	grows there). It's grown as the generator grows it at that place, from the land's own site: a tree's wood cut into
	the map and its crown drawn from the sprig at its foot, a small plant the sprig on a core:growth. Grasses grow as
	the ground's swards, not plants, so they're refused.
*/
namespace plant {

// Grows `species` ("flora:veabroupea") standing on the ground under `foot` (the node over it); what was grown, said
// back. Throws std::invalid_argument saying why it can't (no such species, a grass, not here: water, space, or a
// place it doesn't live).
std::string grow(engine::World &world, v3s16 foot, const std::string &species);

// Where a plant would stand in the column under `from`: the node over the first ground going down (something to stand
// on that isn't a plant's), what's there open or given way to (air, a flower). None within `depth` nodes.
std::optional<v3s16> groundUnder(engine::World &world, v3s16 from, s16 depth);

} // namespace plant
