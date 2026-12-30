// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Holdout, headless (sprint 186; was tests/checks/holdout.sh): the staged game (.output/servers/holdout, as the menu
// plays it) on its own world made from its code, and a body (`--body`) joined over the network as an admin, driven by
// JSON lines on its stdin. The yard is built and the body put in it, round 1's zombies come, /horde cull kills them
// and pays, the wall's panel opens and is asked, round 2 comes, /horde end ends the match and the yard is built again.
// Each is heard in the server's log (horde's own lines) or in the body's. Skipped unless asked (--no-skip):
// tests/checks/holdout.sh does, with the run's secret (TERRA_LOCAL_SECRET) and the folder (HOLDOUT_FOLDER).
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
const std::string HORDE = R"(\[@terraverse/horde\] )";
} // namespace

TEST_CASE("holdout: a match begins, rounds come, kills are paid, the wall opens and a match ends" * doctest::skip())
{
	REQUIRE_MESSAGE(std::getenv("TERRA_LOCAL_SECRET"), "TERRA_LOCAL_SECRET: the run's secret, the body joins by");
	const std::string folder = Played::env("HOLDOUT_FOLDER", ".output/servers/holdout");
	const std::string code = Played::env("HOLDOUT_CODE", "");
	REQUIRE_MESSAGE(!code.empty(), "HOLDOUT_CODE: the game's world code (its game.json's system)");
	CaptureLogOutput log(g_logger);
	TestGame game = TestGame::boot({ .world = worlds::Planet{ .code = code }, .mods = Mods::Folder, .folder = folder,
			.world_mt = { { "creative_mode", "false" }, { "enable_damage", "true" } } });
	game.server().setGate(online::LocalRun::fromEnvironment()->gate(g_version_hash));
	game.server().access().addRole("body", "admin");

	Played body({ .game = game, .log = log,
			.body_log = Played::env("HOLDOUT_BODY_LOG", (game.folder() + "/../holdout-body.txt").c_str()),
			.binary = Played::env("TERRAVERSE_BIN", ".output/bin/terraverse") });
	const auto panel = [](const char *id) { return std::string(R"({"mod":"@terraverse/horde","id":")") + id + R"("})"; };
	using Heard = Played::Heard;

	const std::string said = body.play({
		{ "the game's mods load, with nothing wild", nullptr, "mods: [0-9]+ blocks and [0-9]+ items from .*servers/holdout", 30 },
		{ "a match begins: the yard built", nullptr, HORDE + "a match begins", 60 },
		{ "the body was sent horde's view, as media", nullptr, "views: horde--view.js kept for the page", 5, 1, Heard::Body },
		{ "and its music, kept for the page", nullptr, "views: horde--music--shredder.mp3 kept for the page", 5, 1, Heard::Body },
		{ "round 1 comes", nullptr, HORDE + "round 1: 6 coming", 20 },
		{ "(a few of them in)", nullptr, "", 10 },
		{ "a culled zombie is a kill, paid to who culled it", [&] { body.say("/horde cull"); }, HORDE + "a kill by body", 10 },
		// the wall: a mod's panel, opened, and a sale asked of it as a page asks (sprint 187)
		{ "the wall's panel opens for the body", [&] { body.say("/horde shop"); }, HORDE + "the wall opened for body", 10 },
		{ "the panel's ask reaches its mod",
				[&] { body.ui("panel.event", R"({"mod":"@terraverse/horde","id":"1","name":"buy","args":["arms:kar98k"]})"); },
				HORDE + "body asks the wall for arms:kar98k", 10 },
		// G: the wiki's key, taken by horde for the shop, pressed as a client sends it (sprint 187)
		{ "G, the key horde took, opens the wall",
				[&] { body.ui("panel.close", panel("1")); body.ui("key", R"({"key":"wiki"})"); },
				HORDE + "the wall opened for body", 10, 2 },
		{ "(culling)", [&] { body.ui("panel.close", panel("2")); body.say("/horde cull"); }, "", 4 },
		{ "(culling)", [&] { body.say("/horde cull"); }, "", 4 },
		{ "the round's last dead, round 2 comes", [&] { body.say("/horde cull"); }, HORDE + "round 2: 9 coming", 40 },
		{ "the match ends, overrun", [&] { body.say("/horde end"); }, HORDE + "overrun in round 2", 10 },
		{ "and a new one begins, the yard built again", nullptr, HORDE + "a match begins", 30, 2 },
	});
	CHECK_MESSAGE(Played::count(said, R"(ERROR\[Server\]: mods: \[@terraverse/horde\])") == 0, "horde threw");
}
