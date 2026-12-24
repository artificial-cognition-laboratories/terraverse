// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// TypeScript mods in a real server (was the mods probe, sprint 119): the fixture's mods (tests/checks/mods/fixture,
// prepared by terra into TERRA_MODS_FIXTURE) load in order, declare blocks, run timers in game time, throw from a
// handler, take commands typed at the console, and crash the sidecar once; each is heard in the server's log.
// Skipped unless asked for (--no-skip): it needs terra built and the fixture prepared, which tests/checks/mods/check.sh
// does first, as it type-checks them.
#include "tests/game/check.h"
#include "tests/game/timeline.h"

#include "src/engine/platform/system/log_internal.h"
#include "src/server/server.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/server/runtime/console/command_book.h"
#include <chrono>
#include <cstdlib>
#include <regex>
#include <thread>

using game_test::Mods;
using game_test::TestGame;
using game_test::Timeline;
namespace worlds = game_test::worlds;

namespace {

// Every line the server logged, as one text, to look for what the mods said.
std::string heard(CaptureLogOutput &log);
int count(const std::string &text, const std::string &pattern);

} // namespace

TEST_CASE("mods: the fixture's TypeScript mods load, answer, crash and come back" * doctest::skip())
{
	const char *fixture = std::getenv("TERRA_MODS_FIXTURE");
	REQUIRE_MESSAGE(fixture, "TERRA_MODS_FIXTURE: a server folder terra prepared from tests/checks/mods/fixture");
	CaptureLogOutput log(g_logger);
	TestGame game = TestGame::boot({ .world = worlds::Empty{}, .mods = Mods::Folder, .folder = fixture });
	std::string replies;
	const auto typed = [&](const std::string &line) { replies += "/" + line + " → " + game.server().commands().run("", nullptr, line) + "\n"; };
	Timeline t;
	// the sidecar answers on its own clock: each step given a little of the machine's, as a running server's is
	t.each([](float) { std::this_thread::sleep_for(std::chrono::milliseconds(5)); });
	t.at(1, [&] {
		typed("check 41 words after it");
		typed("check x y");
	});
	t.at(5, [&] { typed("check 1 again"); });
	t.at(6, [&] { typed("check_skip"); });
	t.at(6.5, [&] { typed("check_pause"); });
	t.at(6.8, [&] { typed("check_blocks"); });
	t.at(7.2, [&] { typed("check_bodies"); });
	t.at(7.4, [&] { typed("check_prompt"); });
	t.at(7.6, [&] { typed("check_matter"); });
	t.at(7.8, [&] { typed("check_copy"); });
	t.at(8.0, [&] { typed("check_lay"); });
	t.run(game, 10, 0.05f);

	const std::string said = heard(log);
	CAPTURE(replies);
	{
		INFO("a shape laid (world.lay): each node it reaches its block, cut to what it fills");
		Map &map = game.world().env->getMap();
		const shape::Shape *slab = map.getShape({ 40, 0, 40 });
		REQUIRE(slab);
		CHECK(slab->count() == shape::CELLS / 2);
		CHECK(slab->has({ 3, 7, 3 }));
		CHECK(!slab->has({ 3, 8, 3 }));
		// the arch's middle node under its crown is cut by the curve; a pier's foot, and the crown over it, are whole
		CHECK(map.getShape({ 41, 1, 42 }));
		CHECK(!map.getShape({ 40, 1, 42 }));
		CHECK(!map.getShape({ 41, 2, 42 }));
		CHECK(map.getNode({ 40, 1, 42 }).getContent() == map.getNode({ 40, 0, 40 }).getContent());
	}
	const auto expect = [&](const char *what, const char *pattern) {
		INFO(what);
		CHECK(count(said, pattern) > 0);
	};
	expect("mods load in dependency order, sharing exports", R"(\[@check/greeter\] CHECK greeter loaded: Hello, check\.)");
	expect("blocks and items are registered", "mods: 2 blocks and 1 items from");
	expect("a mod reads the server's settings and its defaults", R"(\[@check/hello\] CHECK settings @check/hello Hello loud=true)");
	expect("each mod's mod is its own, wherever it's called from", R"(\[@check/greeter\] CHECK greeter is @check/greeter)");
	expect("timers run in game time", R"(CHECK after 1\.[0-9] ticks=2 players=0)");
	expect("a throwing handler is reported, with its source", R"(\[@check/hello\] Error: CHECK a handler that throws)");
	expect("the trace names the mod's own file", R"(hello/server/main\.ts:[0-9]+)");
	expect("awaits resume in later windows", "CHECK waited");
	expect("a dead sidecar is noticed", "the sidecar stopped: it exited with status 3");
	expect("and restarted, with the same content", "mods: restarted");
	CHECK_MESSAGE(count(said, R"(CHECK after [0-9.]+ ticks=2)") == 2, "load-time timers count from the restart");
	expect("it carries on after", "CHECK alive after restart");
	expect("a shape's laid", R"(\[@check/hello\] CHECK lay slab=hello:brick pier=hello:brick crown=hello:brick)");
	expect("a command typed reaches its mod, its args parsed", R"(\[@check/hello\] CHECK command from console: 42 words after it)");
	expect("a command typed wrong is answered with its usage", R"(\[@check/hello\] n is a whole number, not x\. Usage: /check <n> <text>)");
	expect("commands answer after a restart", R"(\[@check/hello\] CHECK command from console: 2 again)");
	expect("a skip moves game time on, and settles", R"(\[@check/hello\] CHECK skipped 36[0-9][0-9])");
	expect("a store keeps what's written across a restart", R"(\[@check/hello\] CHECK loads 2)");
	CHECK_MESSAGE(count(said, "CHECK ping 7") == 1, "a schedule is kept across a restart, and comes due once");
	expect("a paused game steps a tick at a time", R"(\[@check/hello\] CHECK stepped a little)");
	expect("a world's land is loaded, filled, read, found and replaced",
			R"(\[@check/hello\] CHECK blocks world bricks=31 lamp=hello:lamp left=31 big=AREA_TOO_LARGE)");
	expect("a block is heated and read, a substance found, a missing sound and substance refused",
			R"(\[@check/hello\] CHECK matter hot=true water=H₂O sound=ASSET_MISSING unknown=SUBSTANCE_UNKNOWN weather=null)");
	expect("an area is copied as data and pasted elsewhere, block for block", R"(\[@check/hello\] CHECK copy palette=2 bricks=120 lamp=hello:lamp)");
	expect("a prompt is made and removed, and one saying nothing refused", R"(\[@check/hello\] CHECK prompt made, removed; empty=ARGUMENT_INVALID)");
	expect("a body is spawned, bred within range, found, sent, hurt to death and heard",
			R"(\[@check/hello\] CHECK bodies found=true kept=true died=1 alive=false)");
	CHECK_MESSAGE(count(said, "ART_NOT_BAKED|art isn't baked|baked it once") == 0, "a boot found art not baked");
	CHECK_MESSAGE(count(said, "their content changed") == 0, "a restart declared different content");
}

namespace {

std::string heard(CaptureLogOutput &log)
{
	std::string out;
	for (const auto &e : log.take())
		out += e.combined + "\n";
	return out;
}

int count(const std::string &text, const std::string &pattern)
{
	const std::regex re(pattern);
	return (int)std::distance(std::sregex_iterator(text.begin(), text.end(), re), std::sregex_iterator());
}

} // namespace
