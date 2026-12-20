// A universe on disk, made from a world code: the game's world folder, and the map
// settings that make it that star system (sprint 119). Made here for both the main menu's
// new worlds (shell/worlds.cpp) and a TypeScript server's first boot (terra serve).
#pragma once

#include <string>

struct SubgameSpec;

namespace universe {

// Make the world folder at `path` for `game`, as the star system `code` is. Throws
// BaseException if it can't be written, an err::Error (terragen's errors.json) if the code isn't one.
// A new world: its folder, its name, the game it plays and the world code its land comes from.
struct Make
{
	const std::string &path;
	const std::string &name;
	const SubgameSpec &game;
	const std::string &code;
	bool atlas_debug = false; // the atlas drawn for debugging (planet_atlas_debug)
};

void make(const Make &m);

// The world code the universe at `path` was made from, or "" if it wasn't made from one.
std::string codeOf(const std::string &path);

} // namespace universe
