// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The whole game, server and all: what only a TestGame can show (its steps, its mods).
#include "tests/game/check.h"

using game_test::TestGame;

TEST_CASE("a game steps with what was built in it still there")
{
	TestGame game = TestGame::boot({});
	const v3s16 at(0, 10, 0);
	game.load(at, at);
	game.set(at, "core:log");
	game.run(2);
	CHECK(game.node(at) == "core:log");
}
