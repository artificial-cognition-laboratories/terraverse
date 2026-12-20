// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The game, for a test: a real server on a world the test describes, its clock turned by the test.
//
//   TestGame game = TestGame::boot({ .world = worlds::Empty{} });
//   game.set({ 0, 0, 0 }, "core:log");
//   game.run(10);
//   CHECK(game.node({ 0, 0, 0 }) == "core:log");
//
// No server thread is started: the test calls each step, so nothing runs while it looks, and a
// run is the same every time. The emerge threads still make land on their own; load() waits for them.
//
// Threads: the test's, which is the server's; the emerge threads, joined by the server's destructor.
// TEMP(2026-12-19): one TestGame a process. The server still reads g_settings, so boot lends it the
// game's settings until each system is given its own (planning: settings injected). ctest runs a
// process a test file, so this costs nothing yet.
#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "tests/game/hold.h"
#include "tests/game/land.h"
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <variant>

class Server;
namespace engine { struct World; }

namespace game_test {

// Which TypeScript mods run. None by default: a clean engine, its own blocks and nothing else. Folder: those of a
// server folder terra has prepared (Opts::folder).
enum class Mods { None, Official, Folder };

class TestGame
{
public:
	struct Opts
	{
		World world = worlds::Empty{};
		Mods mods = Mods::None;
		Settings settings = {};
		std::string folder = ""; // Mods::Folder's, and only its
		Settings world_mt = {};  // more lines of the world's world.mt (its tf_* keys)

	};

	// A whole game, or it throws: the world written to a folder of its own, the server made and started.
	static TestGame boot(Opts o);

	TestGame(TestGame &&) noexcept;
	TestGame &operator=(TestGame &&) noexcept;
	~TestGame();

	// Time. A step is the server's own length (dedicated_server_step).
	void step();
	void run(float seconds);
	// In the machine's time, as the server thread runs it: each step as long as it took, between them what's come in
	// on the network (for a client joined over it, on port()). each(dt) after every step; serving ends when it says.
	void serve(const std::function<bool(float dt)> &each);
	u16 port() const;

	// The world. load() returns once every map block of the box is made (or loaded) and in the map.
	void load(v3s16 a, v3s16 b);
	std::string node(v3s16 p);
	void set(v3s16 p, const std::string &name, u8 param2 = 0);
	// Every map block of the box kept active, as near a player; a planet's landing place (land.h).
	void keep(v3s16 a, v3s16 b);
	v3s16 spawn();

	// The world folder; the world itself (src/engine/engine.h), and the server, for what the verbs above
	// don't reach yet.
	const std::string &folder() const;
	engine::World &world();
	Server &server();

private:
	struct Parts;
	explicit TestGame(std::unique_ptr<Parts> parts);
	std::unique_ptr<Parts> m; // (behind pimpl: a test never includes the server's headers it doesn't use)
};

} // namespace game_test
