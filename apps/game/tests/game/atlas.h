// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// A planet's atlas, as a test finds its way on it: a place on a body (radians) to its node, and back.
#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"
#include <optional>
#include <utility>

namespace engine { struct World; }

namespace game_test::atlas {

// The world's atlas, or it throws where the world isn't a planet.
const planet::Atlas &of(engine::World &world);
// The node of the cell at a place on a body (radians), that layer up, its tile put in the map's window; none past
// the top or the centre.
std::optional<v3s16> node(engine::World &world, double lat, double lon, s64 layer, int body = planet::Atlas::HOME);
// The latitude and longitude (radians) of a node's column; none on seam.
std::optional<std::pair<double, double>> place(engine::World &world, v3s16 p);
// A body's number by its id, or it throws.
int body(engine::World &world, const std::string &id);

} // namespace game_test::atlas
