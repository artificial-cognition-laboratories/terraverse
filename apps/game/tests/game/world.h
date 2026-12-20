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
// Its content is the engine's own (no TypeScript mods: a TestGame runs those). What its mechanics ask of
// players (World::people) is answered with nothing done, and a test may set any of it.
//
// Threads: the test's; the emerge threads, which make land on their own and stop with the world.
// TEMP(2026-12-20): one TestWorld (or TestGame) a process, while the map's generator settings layer over
// g_settings (engine/build/keep/map_settings_manager.cpp: sprint C).
#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "tests/game/hold.h"
#include "tests/game/land.h"
#include "src/engine/settings.h"
#include <memory>
#include <string>

namespace engine { struct World; }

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

	// The world's folder; the world itself, for what the verbs above don't reach yet.
	const std::string &folder() const;
	engine::World &world();

private:
	struct Parts;
	explicit TestWorld(std::unique_ptr<Parts> parts);
	std::unique_ptr<Parts> m;
};

} // namespace game_test
