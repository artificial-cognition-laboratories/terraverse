// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The engine's door: a world, and everything in it, with no network (.agents/planning/arc-testing.md, phase 2).
// build/ makes a world (define, make, keep), runtime/ is it running (state, sim, game), render/ draws one.
//
// TEMP(2026-12-19): World is coming out of Server a slice at a time. Slice 1, this: the parts of the world we
// wrote, owned here and filled in by Server::init as they were (Server holds a World and its accessors read
// it). Next: Luanti's parts (the environment, map, emerge, definitions) and the world's lock, then World
// builds itself (static boot(Opts)) and each mechanic is handed World's parts instead of the server.
//
// Threads: the server's, which steps it; the emerge threads, which write its map under its lock.
#pragma once

#include "library/universe/worlds/gen/terra/planet/planet.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include <memory>
#include <optional>
#include <vector>

struct ServerMatter;
struct ServerTerra;
namespace orbit { class Field; class Flight; }
namespace pile { class Piles; }
namespace workshop { class Materials; class Workshop; }

namespace engine {

struct World
{
	World();
	~World(); // (in engine.cpp, where its parts are whole types)
	World(const World &) = delete;
	World &operator=(const World &) = delete;

	// The planet: its bodies, laid round their spheres, and which tiles are in the map. None for a
	// world that isn't on the atlas.
	std::optional<planet::Atlas> atlas;
	std::vector<terragen::BodyWorld> bodies;
	std::optional<planet::Pager> pager;
	// Flight under the home body's gravity and air, and gravity as a field over every body.
	std::unique_ptr<orbit::Flight> flight;
	std::unique_ptr<orbit::Field> field;
	// What the terra generator keeps between chunks: rivers, forests, the shore.
	std::unique_ptr<ServerTerra> terra;
	// Its systems: what each block weighs and holds in a machine, the machines, loose ground, its matter.
	std::unique_ptr<workshop::Materials> materials;
	std::unique_ptr<workshop::Workshop> machines;
	std::unique_ptr<pile::Piles> piles;
	std::unique_ptr<ServerMatter> matter; // (made at the first block registered with it: runtime/sim/rules/matter.h)
};

} // namespace engine
