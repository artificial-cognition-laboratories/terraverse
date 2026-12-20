// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The engine's door: a world, and everything in it, with no network (.agents/planning/arc-testing.md, phase 2).
// build/ makes a world (define, make, keep), runtime/ is it running (state, sim, game), render/ draws one.
//
// A world is built from Opts, opened, has its content registered by whoever hosts it, and is started
// (open, start). Its mechanics take it (World&), and what they ask of the people in it is People, answered by
// the host. TEMP(2026-12-20): its settings coming in Opts are what's left (arc-testing.md, phase 2).
//
// Threads: the server's, which steps it; the emerge threads, which write its map under its lock.
#pragma once

#include "library/universe/worlds/gen/terra/planet/planet.h"
#include "src/engine/definitions.h"
#include "src/engine/runtime/game/people.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include "src/engine/runtime/state/map/voxel/voxel.h"
#include "src/engine/runtime/sim/machines/workshop/design.h"
#include "src/engine/platform/util/math/numeric.h"
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

class EmergeManager;
class MetricsBackend;
class ServerMap;
struct RiverNews;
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
		bool alone = false;       // played by one person on this machine: their body isn't checked for cheating
		// One of its own threads (emerge) failed and can't go on: the host stops the world, saying why.
		std::function<void(const std::string &why)> failed;
	};
	explicit World(Opts o);

	// A world is opened, then its content's registered by whoever hosts it (the engine's own, its mods': into
	// items, nodes, crafts, terra->forests, then terraRegisterMatter), then it's started. Each throws a
	// ServerError saying why the world can't be played.
	struct Open
	{
		MetricsBackend *metrics = nullptr;
	};
	// Its generator's threads, its map (its saved settings over the generator's), and its planet if it's one.
	void open(Open o);
	struct Start
	{
		MetricsBackend *metrics = nullptr;
		std::map<std::string, workshop::Design> designs; // the mods' machines and parts, by item
		// Its settings, as the host's are once the world's own are read over them (world.mt, the game's):
		std::optional<v3f> spawn;  // where every player starts, in nodes, if fixed (static_spawnpoint): else found
		float liquids_every = 1;   // s between liquids' flowing (liquid_update)
		float unload_after = 29;   // s a map block goes unused before it's unloaded (server_unload_unused_data_timeout)
	};
	// Its definitions closed; the environment on its map, its field, machines and loose ground; the generator
	// made; its saved state loaded.
	void start(Start o);

	// One step of its clock, `dtime` seconds: everything in it moves, as Server::AsyncRunStep did, under its
	// lock. What it says happened is for the host to tell its players.
	struct Stepped
	{
		bool matter = false;            // the matter stepped: its reactions are readable till the next step
		std::vector<RiverNews> rivers;  // what each player's to be told of the rivers round them (every 2 s)
	};
	[[nodiscard]] Stepped step(float dtime);

	// Where every player starts, if it's fixed (set at start): else findSpawn finds it.
	std::optional<v3f> spawn;
	~World(); // (in engine.cpp, where its parts are whole types)

	const std::string folder;
	const std::string share;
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
	// The three, as the engine's older code asks for them (and the world's parts are built with).
	Definitions defs;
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
	} shore;

private:
	std::unique_ptr<ServerMap> m_map; // opened: the environment's once it starts
	float m_liquids_every = 1;
	float m_unload_after = 29;
	// how long to each of its slower steps
	struct Clocks
	{
		float rivers = 0, lakes = 0, window = 0, liquids = 0;
		IntervalLimiter unload;
	} m_clocks; // (made at the first block registered with it: runtime/sim/rules/matter.h)
};

} // namespace engine
