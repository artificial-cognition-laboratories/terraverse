// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Delve, headless (sprint 196): the staged game (.output/servers/poe, as the menu plays it) on its disc, and a body
// joined as an admin. The town and its camps are built as the body comes; it goes to a camp, which wakes, kills its
// people (/delve cull, by its hand), and opens its chest, taking it for the town. Skipped unless asked (--no-skip):
// tests/checks/delve.sh does, with the run's secret (TERRA_LOCAL_SECRET) and the folder (DELVE_FOLDER).
#include "tests/game/check.h"

#include "src/engine/platform/base/version.h"
#include "src/server/platform/access/access.h"
#include "src/server/platform/online/local.h"
#include "src/server/server.h"
#include "tests/game/played.h"
#include <cstdlib>

using game_test::Mods;
using game_test::Played;
using game_test::TestGame;
namespace worlds = game_test::worlds;

namespace {
const std::string DELVE = R"(\[@terraverse/delve\] delve: )";
} // namespace

TEST_CASE("delve: the town and camps are built, a camp wakes, is cleared and taken" * doctest::skip())
{
	REQUIRE_MESSAGE(std::getenv("TERRA_LOCAL_SECRET"), "TERRA_LOCAL_SECRET: the run's secret, the body joins by");
	const std::string folder = Played::env("DELVE_FOLDER", ".output/servers/poe");
	const std::string code = Played::env("DELVE_CODE", "");
	REQUIRE_MESSAGE(!code.empty(), "DELVE_CODE: the game's world code (its game.json's system)");
	CaptureLogOutput log(g_logger);
	TestGame game = TestGame::boot({ .world = worlds::Planet{ .code = code }, .mods = Mods::Folder, .folder = folder,
			.world_mt = { { "creative_mode", "false" }, { "enable_damage", "true" } } });
	game.server().setGate(online::LocalRun::fromEnvironment()->gate(g_version_hash));
	game.server().access().addRole("body", "admin");

	Played body({ .game = game, .log = log,
			.body_log = Played::env("DELVE_BODY_LOG", (game.folder() + "/../delve-body.txt").c_str()),
			.binary = Played::env("TERRAVERSE_BIN", ".output/bin/terraverse") });

	const std::string said = body.play({
		{ "the game's mods load", nullptr, "mods: [0-9]+ blocks and [0-9]+ items from .*servers/poe", 30 },
		{ "the town and its camps are built as the body comes", nullptr, DELVE + "[1-9][0-9]* camps \\(0 the town's\\)", 120 },
		{ "(the body arrives in town)", nullptr, "", 15 },
		{ "a camp wakes as the body comes to it", [&] { body.say("/delve camp"); }, DELVE + ".* Camp woke, [0-9]+ standing", 60 },
		{ "its people killed, it's cleared", [&] { body.say("/delve cull"); }, DELVE + ".* Camp cleared", 10 },
		{ "its chest opened, it's the town's", [&] { body.say("/delve open"); }, DELVE + ".* Camp taken by body", 10 },
		// the build set as engine stats: life from the rules (40 at level 1, more as XP came), read back from the engine
		{ "their build's life is the engine's", [&] { body.say("/delve stats"); }, "life [0-9]+/(4[0-9]|[5-9][0-9]), armour 0%, worn 0", 10, 1, Played::Heard::Body },
		// a shop: opened, and a potion asked for as its panel asks (the chest's coin pays for it)
		{ "(the apothecary opened)", [&] { body.say("/delve shop apothecary"); }, "", 3 },
		{ "the apothecary sells", [&] {
			body.ui("panel.event", R"({"mod":"@terraverse/delve","id":"1","name":"buy","args":["delve:life_potion"]})");
		}, DELVE + "body bought delve:life_potion at the apothecary", 10 },
	});
	CHECK_MESSAGE(Played::count(said, R"(ERROR\[Server\]: mods: \[@terraverse/delve\])") == 0, "delve threw");
}
