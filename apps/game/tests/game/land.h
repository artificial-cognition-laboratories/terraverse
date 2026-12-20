// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The land a test's world is, and that world written to a folder as the engine reads one.
#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <string>
#include <variant>

namespace engine { struct World; }

namespace game_test {

namespace worlds {
// Air everywhere: the test builds what it needs.
struct Empty
{
};
} // namespace worlds

// What the land is. More shapes (a flat ground, a terra planet by its code) join as tests need them.
using World = std::variant<worlds::Empty>;

// The files the engine reads a world from (which game, its databases, its land), in a folder made under
// `scratch`; returns the world's folder.
std::string writeWorld(const std::string &scratch, const World &world);

// A world's map, as a test reaches it: load() returns once every map block of the box is made (or loaded)
// and in the map (the emerge threads make them, on their own), or throws after LOAD_LIMIT; a node's name, and
// a node set by name. Each under the world's lock.
namespace land {
void load(engine::World &world, v3s16 a, v3s16 b);
std::string node(engine::World &world, v3s16 p);
void set(engine::World &world, v3s16 p, const std::string &name, u8 param2 = 0);
} // namespace land

} // namespace game_test
