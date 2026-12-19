// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// doctest's runner for the game's tests, inside the engine (`terraverse --run-game-tests [doctest's
// options]`): the engine isn't a library a test binary could link yet, so its tests live in it, after
// main has read the settings and found the share directory, as its unit modules do.
#define DOCTEST_CONFIG_IMPLEMENT
#include "tests/game/check.h"
#include "tests/game/run.h"

int run_game_tests(int argc, char *argv[])
{
	doctest::Context context(argc, argv);
	return context.run();
}
