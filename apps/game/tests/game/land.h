// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The land a test's world is, and that world written to a folder as the engine reads one.
#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <string>
#include <variant>

namespace engine { struct World; }
class PlayerSAO;

namespace game_test {

namespace worlds {
// Air everywhere: the test builds what it needs.
struct Empty
{
};
// One block, at and under one height, everywhere a test loads; air over it.
struct Flat
{
	std::string ground = "core:stone";
	s16 top = 0; // the highest node of the ground
};
// A planet from its world code, made as the game makes one (engine/build/keep/universe.h): its land,
// its rock, its trees. Slow to make: a test loads only what it looks at.
struct Planet
{
	std::string code;
	std::string atlas = ""; // its atlas's code (terragen::Atlas::code), over the one its size makes: a bigger planet
	bool debug = false;     // the atlas's debug sphere: its ground painted by where it lies (planet_atlas_debug)
};
} // namespace worlds

// What the land is.
using World = std::variant<worlds::Empty, worlds::Flat, worlds::Planet>;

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
// Every map block of the box kept active, as near a player (a world with no one in it has none active: what's
// dropped or falling there is put away mid-air).
void keep(engine::World &world, v3s16 a, v3s16 b);
// Where a player lands on a planet's home body (its node), or throws where there's no land to stand on.
v3s16 spawn(engine::World &world);
// A player, as a body with no client: in the world at `at` (nodes), its feet there, its peer's number the caller's.
PlayerSAO &join(engine::World &w, const std::string &name, v3f at, u16 peer);
// What the land is, laid where load() made a box: a flat world's ground (other shapes are made by their generator).
void lay(engine::World &world, const World &shape, v3s16 a, v3s16 b);
} // namespace land

} // namespace game_test
