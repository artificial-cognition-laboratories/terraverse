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
#include "src/engine/platform/system/log_internal.h"
#include "src/server/platform/access/access.h"
#include "src/server/platform/online/local.h"
#include "src/server/server.h"
#include <cstdio>
#ifdef _WIN32 // (the CRT names them with an underscore)
#define popen _popen
#define pclose _pclose
#endif
#include <cstdlib>
#include <fstream>
#include <functional>
#include <regex>
#include <sstream>

using game_test::Mods;
using game_test::TestGame;
namespace worlds = game_test::worlds;

namespace {

enum class Heard { Server, Body };

// One step of what's done and then waited for: `go` on entering, then until `pattern` is heard `times` times or `seconds`
// pass (a check that fails, then on: the rest still say what they say). No pattern: only a wait.
struct Stage
{
	const char *what;
	std::function<void()> go;
	std::string pattern;
	double seconds;
	int times = 1;
	Heard in = Heard::Server;
};

std::string env(const char *name, const char *otherwise);
std::string text(const std::string &path);
int count(const std::string &text, const std::string &pattern);

const std::string HORDE = R"(\[@terraverse/horde\] )";

} // namespace

TEST_CASE("holdout: a match begins, rounds come, kills are paid, the wall opens and a match ends" * doctest::skip())
{
	REQUIRE_MESSAGE(std::getenv("TERRA_LOCAL_SECRET"), "TERRA_LOCAL_SECRET: the run's secret, the body joins by");
	const std::string folder = env("HOLDOUT_FOLDER", ".output/servers/holdout");
	const std::string code = env("HOLDOUT_CODE", "");
	REQUIRE_MESSAGE(!code.empty(), "HOLDOUT_CODE: the game's world code (its game.json's system)");
	CaptureLogOutput log(g_logger);
	TestGame game = TestGame::boot({ .world = worlds::Planet{ .code = code }, .mods = Mods::Folder, .folder = folder,
			.world_mt = { { "creative_mode", "false" }, { "enable_damage", "true" } } });
	game.server().setGate(online::LocalRun::fromEnvironment()->gate(g_version_hash));
	game.server().access().addRole("body", "admin");

	const std::string body_log = env("HOLDOUT_BODY_LOG", (game.folder() + "/../holdout-body.txt").c_str());
	FILE *body = popen(("exec " + env("TERRAVERSE_BIN", ".output/bin/terraverse") + " --body --address 127.0.0.1 --port " +
			std::to_string(game.port()) + " --name body > " + body_log + " 2>&1").c_str(), "w");
	REQUIRE(body);
	const auto send = [&](const std::string &line) { fputs((line + "\n").c_str(), body); fflush(body); };
	const auto say = [&](const char *words) { send(std::string(R"({"t":"say","text":")") + words + R"("})"); };
	const auto ui = [&](const char *name, const char *payload) {
		send(std::string(R"({"t":"ui","name":")") + name + R"(","payload":)" + payload + "}");
	};
	const auto panel = [](const char *id) { return std::string(R"({"mod":"@terraverse/horde","id":")") + id + R"("})"; };

	const std::vector<Stage> stages = {
		{ "the game's mods load, with nothing wild", nullptr, "mods: [0-9]+ blocks and [0-9]+ items from .*servers/holdout", 30 },
		{ "a match begins: the yard built", nullptr, HORDE + "a match begins", 60 },
		{ "the body was sent horde's view, as media", nullptr, "views: horde--view.js kept for the page", 5, 1, Heard::Body },
		{ "and its music, kept for the page", nullptr, "views: horde--music--shredder.mp3 kept for the page", 5, 1, Heard::Body },
		{ "round 1 comes", nullptr, HORDE + "round 1: 6 coming", 20 },
		{ "(a few of them in)", nullptr, "", 10 },
		{ "a culled zombie is a kill, paid to who culled it", [&] { say("/horde cull"); }, HORDE + "a kill by body", 10 },
		// the wall: a mod's panel, opened, and a sale asked of it as a page asks (sprint 187)
		{ "the wall's panel opens for the body", [&] { say("/horde shop"); }, HORDE + "the wall opened for body", 10 },
		{ "the panel's ask reaches its mod",
				[&] { ui("panel.event", R"({"mod":"@terraverse/horde","id":"1","name":"buy","args":["shells"]})"); },
				HORDE + "body asks the wall for shells", 10 },
		// G: the wiki's key, taken by horde for the shop, pressed as a client sends it (sprint 187)
		{ "G, the key horde took, opens the wall",
				[&] { ui("panel.close", panel("1").c_str()); ui("key", R"({"key":"wiki"})"); },
				HORDE + "the wall opened for body", 10, 2 },
		{ "(culling)", [&] { ui("panel.close", panel("2").c_str()); say("/horde cull"); }, "", 4 },
		{ "(culling)", [&] { say("/horde cull"); }, "", 4 },
		{ "the round's last dead, round 2 comes", [&] { say("/horde cull"); }, HORDE + "round 2: 9 coming", 40 },
		{ "the match ends, overrun", [&] { say("/horde end"); }, HORDE + "overrun in round 2", 10 },
		{ "and a new one begins, the yard built again", nullptr, HORDE + "a match begins", 30, 2 },
	};

	std::string said; // everything the server's logged so far
	size_t at = 0;
	double waited = 0;
	bool entered = false;
	game.serve([&](float dtime) {
		for (const auto &e : log.take())
			said += e.combined + "\n";
		const Stage &s = stages[at];
		if (!entered) {
			entered = true;
			if (s.go)
				s.go();
		}
		waited += dtime;
		const bool heard = !s.pattern.empty() && count(s.in == Heard::Server ? said : text(body_log), s.pattern) >= s.times;
		if (s.pattern.empty() ? waited < s.seconds : !heard && waited < s.seconds)
			return true;
		if (!s.pattern.empty())
			CHECK_MESSAGE(heard, s.what, " (not heard in ", s.seconds, " s: ", s.pattern, ")");
		waited = 0;
		entered = false;
		return ++at < stages.size();
	});
	CHECK_MESSAGE(count(said, R"(ERROR\[Server\]: mods: \[@terraverse/horde\])") == 0, "horde threw");
	send(R"({"t":"leave"})");
	pclose(body);
}

namespace {

std::string env(const char *name, const char *otherwise)
{
	const char *v = std::getenv(name);
	return v && *v ? v : otherwise;
}

std::string text(const std::string &path)
{
	std::ifstream in(path);
	std::stringstream all;
	all << in.rdbuf();
	return all.str();
}

int count(const std::string &text, const std::string &pattern)
{
	const std::regex re(pattern);
	return (int)std::distance(std::sregex_iterator(text.begin(), text.end(), re), std::sregex_iterator());
}

} // namespace
