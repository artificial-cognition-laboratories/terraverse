// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The engine's door: a world, and everything in it, with no network (.agents/planning/arc-testing.md, phase 2).
// build/ makes a world (define, make, keep), runtime/ is it running (state, sim, game), render/ draws one.
//
// TEMP(2026-12-19): World is coming out of Server a slice at a time. Slices 1 and 2, this: every part of the
// world and its lock, owned here and filled in by Server::init as they were (Server holds a World and its
// accessors read it). Next: World builds itself (static boot(Opts)), and each mechanic, then the environment
// and emerge, is handed World's parts instead of the server.
//
// Threads: the server's, which steps it; the emerge threads, which write its map under its lock.
#pragma once

#include "library/universe/worlds/gen/terra/planet/planet.h"
#include "src/engine/runtime/game/people.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include "src/engine/runtime/state/map/voxel/voxel.h"
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

class EmergeManager;
class IWritableCraftDefManager;
class IWritableItemDefManager;
class NodeDefManager;
class ServerEnvironment;
struct ServerMatter;
struct ServerTerra;
namespace orbit { class Field; class Flight; }
namespace pile { class Piles; }
namespace workshop { class Materials; class Workshop; }

namespace engine {

struct World
{
	struct Opts
	{
		std::string folder; // the world's folder: where it's kept (world.mt, map.sqlite, matter.bin, …)
		std::string share;  // the game's shipped data (its matter/, …): the share directory
		std::optional<v3f> spawn; // where every player starts, in nodes, if fixed (static_spawnpoint): else found
		bool alone = false;       // played by one person on this machine: their body isn't checked for cheating
		// One of its own threads (emerge) failed and can't go on: the host stops the world, saying why.
		std::function<void(const std::string &why)> failed;
	};
	explicit World(Opts o);
	~World(); // (in engine.cpp, where its parts are whole types)

	const std::string folder;
	const std::string share;
	const std::optional<v3f> spawn;
	const bool alone;
	const std::function<void(const std::string &why)> failed;
	World(const World &) = delete;
	World &operator=(const World &) = delete;

	// Its parts are made in the order below and go in the reverse, so each outlives what uses it: the lock
	// everything, the definitions the map, emerge the environment, the environment the systems on it.

	// Held by whoever reads or writes the environment (the server's step, packets, the emerge threads):
	// Server::EnvAutoLock.
	std::mutex lock;
	// Seconds the world has been stepped: what its caches age by (the planet's pager). The server advances it.
	double uptime = 0;
	// What its items, blocks and recipes are: filled in while content registers, then closed.
	std::unique_ptr<IWritableItemDefManager> items;
	std::unique_ptr<NodeDefManager> nodes;
	std::unique_ptr<IWritableCraftDefManager> crafts;
	// Making and loading its map blocks, on threads of its own (build/keep/emerge.h).
	std::unique_ptr<EmergeManager> emerge;
	// The map and everything on it: blocks, objects, players' bodies (runtime/state/world/environment).
	std::unique_ptr<ServerEnvironment> env;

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
	// What its mechanics ask of the people in it (told, allowed, wearing): the host fills it in.
	People people;
	std::unique_ptr<ServerMatter> matter;

	// The area of the map being made (by an emerge thread, under the lock): edits in it aren't told to anyone,
	// as no one's been sent those blocks yet.
	VoxelArea making;
	// A chunk's wet shore, from the emerge threads as they make it, filled with water at the next step
	// (terraFillShore).
	struct Shore
	{
		void add(std::vector<v3s16> &&blocks);
		[[nodiscard]] std::vector<v3s16> take();

	private:
		std::mutex m_lock;
		std::vector<v3s16> m_blocks;
	} shore; // (made at the first block registered with it: runtime/sim/rules/matter.h)
};

} // namespace engine
