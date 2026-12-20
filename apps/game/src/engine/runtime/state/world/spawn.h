// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"

namespace engine { struct World; }

// Where a new or dead player stands (BS): the world's fixed spawn if it has one, on a planet the land nearest
// the equator, else a dry place near the origin, emerging the map to find it.
v3f findSpawn(engine::World &world);
