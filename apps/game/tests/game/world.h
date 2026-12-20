// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// A world, for a test: the engine's own, with no server, network or mods (src/engine/engine.h).
//
//   TestWorld world = TestWorld::boot({});
//   world.load({ -2, 0, -2 }, { 2, 4, 2 });
//   world.set({ 0, 1, 0 }, "core:log");
//   world.run(10);
//   CHECK(world.node({ 0, 1, 0 }) == "core:log");
//
// Its content is the engine's own (no TypeScript mods: a TestGame runs those). Its players are bodies with no
// client (join); what its mechanics tell them and everyone near (World::people) is written down, a line each,
// for the test to read (told), and a test may set any of it.
//
// Threads: the test's; the emerge threads, which make land on their own and stop with the world.
// Any number at once, each in its own folder with its own settings (tests/game/clock.cpp). Built into
// terraverse-world, which links the engine alone.
#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "tests/game/hold.h"
#include "tests/game/land.h"
#include "src/engine/settings.h"
#include <memory>
#include <string>
#include <vector>

namespace engine { struct World; }
class PlayerSAO;

namespace game_test {

class TestWorld
{
public:
	struct Opts
	{
		World world = worlds::Empty{};
		engine::WorldSettings settings = {}; // the world's, as the game ships them unless a test says
	};

	// A whole world, or it throws: written to a folder of its own, opened, its content registered, started.
	static TestWorld boot(Opts o);

	TestWorld(TestWorld &&) noexcept;
	TestWorld &operator=(TestWorld &&) noexcept;
	~TestWorld();

	// Time. A step is the server's own length (its settings' active.step); nobody's told what happened.
	void step();
	void run(float seconds);

	// The map: load() returns once every map block of the box is made (or loaded) and in the map.
	void load(v3s16 a, v3s16 b);
	std::string node(v3s16 p);
	void set(v3s16 p, const std::string &name, u8 param2 = 0);
	// Every map block of the box kept active, as near a player (a world with no one in it has none active: what's
	// dropped or falling there is put away mid-air).
	void keep(v3s16 a, v3s16 b);
	// A planet's: where a player lands on its home body.
	v3s16 spawn();

	// A player, as a body with no client: in the world at `at` (nodes), its feet there. A name's once.
	PlayerSAO &join(const std::string &name, v3f at);
	// What the world told its players and everyone near, a line each in the order it happened: "notify alice:
	// <line>", "hurt alice", "health alice", "sound <media>", "particles", "done break|place x,y,z <block> by <who>".
	std::vector<std::string> told() const;

	// The world's folder; the world itself, for what the verbs above don't reach yet.
	const std::string &folder() const;
	engine::World &world();

private:
	struct Parts;
	explicit TestWorld(std::unique_ptr<Parts> parts);
	std::unique_ptr<Parts> m;
};

} // namespace game_test
