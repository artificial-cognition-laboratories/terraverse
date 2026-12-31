// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// A whole body's skills (sprint 209): the client with no window, joined over the network as a mind's is, asked to look,
// find and go by the lines terra sends it, over what a TestGame lays before it. What the mover alone can show is
// wayfinding.cpp's; here is what only the client has: swimming, ladders, gates the server opens, others that move,
// dying, being put elsewhere, and the pipe itself. Skipped unless asked: tests/checks/body.sh runs it, with the run's
// secret (TERRA_LOCAL_SECRET). One world for all of it (a TestGame a process), each part on ground of its own.
#include "tests/game/check.h"
#include "library/universe/entities/movement/movement.h"

#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "tests/game/worn.h"
#include <chrono>
#include <cstdlib>

using game_test::Mods;
using game_test::TestGame;
using game_test::Worn;
namespace worlds = game_test::worlds;

namespace {

std::string said(const Json::Value &v)
{
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "";
	return Json::writeString(writer, v);
}
// { "at": [x, z, y] } of a node, stood in.
std::string at(v3s16 n) { return "{\"at\":[" + std::to_string(n.X) + "," + std::to_string(n.Z) + "," + std::to_string(n.Y - 0.5f) + "]}"; }
std::string outcome(const Json::Value &v) { return v["result"]["outcome"].asString(); }
#define ARRIVED(v, where) CHECK_MESSAGE(outcome(v) == "arrived", where, ": ", said(v))

void laid(TestGame &game, v3s16 a, v3s16 b, const std::string &name, u8 param2 = 0)
{
	for (s16 x = a.X; x <= b.X; x++)
		for (s16 y = a.Y; y <= b.Y; y++)
			for (s16 z = a.Z; z <= b.Z; z++)
				game.set({ x, y, z }, name, param2);
}

} // namespace

TEST_CASE("body: asked over its pipe, it looks, finds, goes and follows, and says why when it can't" * doctest::skip())
{
	REQUIRE_MESSAGE(std::getenv("TERRA_LOCAL_SECRET"), "TERRA_LOCAL_SECRET: the run's secret, the body joins by");
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official, .settings = { { "static_spawnpoint", "0,1,0" } },
			.world_mt = { { "enable_damage", "true" } } });
	game.load({ -40, -8, -40 }, { 40, 20, 40 });
	const char *kept = std::getenv("WAYS_FOLDER");
	Worn body({ .game = game, .fit = R"({"senses":{"position":{"rate":10},"interoception":{},"chat":{}},"knows":"seen","truth":true})",
			.folder = kept ? kept : game.folder() });
	body.run(3); // its ground come

	MESSAGE("its fit is its manifest");
	{
		CHECK(body.hello()["senses"].size() == 4); // (and /reflexes, of a body with any)
		CHECK(body.hello()["skills"].size() == 28);
		CHECK(body.read("/position") > 5);
		CHECK(body.read("/imu") == 0);
		CHECK(body.truth()["v"].size() == body.hello()["truth"].size());
	}

	MESSAGE("knowing");
	{
		game.set({ 0, 1, 6 }, "furniture:oak_chest");
		body.put({ 0, 0.5f, 0 });
		const Json::Value self = body.ask("self", "{}");
		CHECK_MESSAGE(self["result"]["is"] == "on the ground", said(self));
		CHECK(!self["result"]["name"].asString().empty());
		Json::Value turned = body.ask("lookAt", at({ 0, 1, 6 }));
		CHECK_MESSAGE(turned["state"] == "succeeded", said(turned));
		body.run(1);
		const Json::Value look = body.ask("look", "{}");
		CHECK_MESSAGE(look["result"]["looking_at"]["block"] == "furniture:oak_chest", said(look));
		Json::Value found = body.ask("find", R"({"what":"oak chest"})");
		REQUIRE_MESSAGE(found["result"]["blocks"].size() == 1, said(found));
		CHECK(found["result"]["blocks"][0]["way"] == "north");
		// behind it, unseen: not known of, and it doesn't say it is
		game.set({ 0, 1, -7 }, "furniture:oak_table");
		body.run(1);
		found = body.ask("find", R"({"what":"furniture:oak_table"})");
		CHECK_MESSAGE((found["state"] == "succeeded" && found["result"]["blocks"].empty()), said(found));
	}

	MESSAGE("refusing");
	{
		const Json::Value no = body.ask("find", R"({"what":"oka chset"})");
		CHECK_MESSAGE((no["state"] == "failed" && outcome(no) == "unknown_name"), said(no));
		CHECK(outcome(body.ask("goTo", "{}")) == "bad_args");
		CHECK(outcome(body.ask("goTo", R"({"at":[1,2,3],"wihtin":2})")) == "bad_args");
		CHECK(outcome(body.ask("goTo", R"({"at":[1,"2",3]})")) == "bad_args");
		CHECK(outcome(body.ask("goTo", R"({"entity":4242})")) == "unknown_entity");
		CHECK(outcome(body.ask("fly", "{}")) == "unknown_skill");
		CHECK(outcome(body.ask("goTo", R"({"at":[30000,0]})")) == "too_far");
	}

	MESSAGE("going: to a block, to a place, and one skill with the legs at a time");
	{
		Json::Value went = body.ask("goTo", R"({"what":"oak chest"})");
		ARRIVED(went, "the chest");
		CHECK((body.foot() - v3f(0, 0.5f, 6)).getLength() < 3);
		const std::string far = body.begin("goTo", R"({"at":[0,-14]})");
		body.run(1.5f);
		const Json::Value stopped = body.ask("stop", "{}");
		CHECK_MESSAGE(stopped["result"]["stopped"] == "goTo", said(stopped));
		went = body.wait(far, 2);
		CHECK_MESSAGE((went["state"] == "cancelled" && outcome(went) == "stopped"), said(went));
		CHECK(body.progress(far) >= 2);
		const std::string one = body.begin("goTo", at({ -10, 1, 0 })), two = body.begin("goTo", at({ 0, 1, 0 }));
		CHECK(outcome(body.wait(one, 5)) == "replaced");
		ARRIVED(body.wait(two, 20), "the second");
		const std::string let = body.begin("goTo", at({ -10, 1, 0 }));
		body.run(0.5f);
		body.cancel(let);
		CHECK(body.wait(let, 5)["state"] == "cancelled");
		// the mind's own legs
		const std::string mine = body.begin("goTo", at({ -10, 1, 0 }));
		body.run(0.5f);
		Json::Value legs;
		std::istringstream(R"({"t":"cmd","ch":"/legs","seq":1,"v":[0,0,0,0,0,0,0]})") >> legs;
		body.send(legs);
		CHECK(outcome(body.wait(mine, 5)) == "taken_over");
	}

	MESSAGE("over open ground, running");
	{
		body.put({ -35, 0.5f, -30 });
		const Json::Value went = body.ask("goTo", at({ 0, 1, -30 }), 20);
		ARRIVED(went, "35 nodes off");
		const float took = went["result"]["took"].asFloat();
		CHECK_MESSAGE(took < 35 / (movement::JOG * 1.2f), took, " s"); // walked, it's 10
		MESSAGE("35 nodes in ", took, " s");
	}

	MESSAGE("through a gate in a wall");
	{
		laid(game, { 10, 1, -39 }, { 10, 4, 39 }, "core:stone");
		laid(game, { 10, 1, 0 }, { 10, 2, 0 }, "air");
		game.set({ 10, 1, 0 }, "furniture:oak_gate", 1);
		body.put({ 5, 0.5f, 0 });
		ARRIVED(body.ask("goTo", at({ 14, 1, 0 }), 40), "past the gate");
		CHECK(body.foot().X > 12);
	}

	MESSAGE("up a ladder");
	{
		laid(game, { 20, 1, 4 }, { 26, 8, 10 }, "core:stone");
		laid(game, { 23, 1, 3 }, { 23, 8, 3 }, "furniture:oak_ladder", 4); // against the wall's −z face
		body.put({ 23, 0.5f, -2 });
		const Json::Value went = body.ask("goTo", at({ 23, 9, 7 }), 60);
		ARRIVED(went, "the top of the ladder");
		ARRIVED(body.ask("goTo", at({ 23, 1, -4 }), 60), "down it again");
		CHECK(body.ask("self", "{}")["result"]["health"].asInt() == 20);
	}

	MESSAGE("over water, swimming");
	{
		laid(game, { 14, -4, -30 }, { 38, 0, -14 }, "core:stone");
		laid(game, { 18, -3, -40 }, { 26, 0, -10 }, "core:water_source");
		body.put({ 15, 0.5f, -22 });
		const Json::Value went = body.ask("goTo", at({ 30, 1, -22 }), 60);
		ARRIVED(went, "the far bank");
		// left in it with nothing asked, it keeps its head up, that being a reflex it's turned on; and from the bottom, it comes up and goes on
		CHECK(body.ask("reflexes", R"({"on":["air"]})")["result"]["on"].size() == 1);
		laid(game, { 18, -12, -22 }, { 24, 0, -16 }, "core:water_source");
		body.put({ 21, -0.5f, -19 });
		body.run(20);
		CHECK_MESSAGE(body.foot().Y > -2, "it sank to ", body.foot().Y);
		CHECK(body.ask("self", "{}", 5)["result"]["breath"].asInt() >= 9);
		body.put({ 21, -11, -19 });
		const Json::Value up = body.ask("goTo", at({ 15, 1, -19 }), 60);
		ARRIVED(up, "up from the bottom");
	}

	MESSAGE("someone who moves");
	{
		engine::World &w = game.world();
		body.put({ -20, 0.5f, -10 });
		Worn other({ .game = game, .fit = R"({"senses":{}})", .name = "other", .folder = kept ? kept : game.folder() });
		other.put({ -20, 0.5f, -4 });
		body.ask("lookAt", at({ -20, 1, -4 }));
		body.run(1);
		const Json::Value known = body.ask("entities", R"({"kind":"player"})");
		REQUIRE_MESSAGE(known["result"]["entities"].size() == 1, said(known));
		CHECK(known["result"]["entities"][0]["name"] == "other");
		const std::string id = known["result"]["entities"][0]["entity"].asString();
		const std::string after = body.begin("follow", "{\"entity\":" + id + ",\"seconds\":14}");
		const std::string away = other.begin("goTo", at({ -30, 1, 12 }));
		const Json::Value followed = body.wait(after, 25);
		CHECK_MESSAGE(outcome(followed) == "followed", said(followed));
		CHECK((body.foot() - other.foot()).getLength() < 5);
		// stood by it, they slip round behind it without a word, just out of hearing: it turns and finds them
		body.put({ -20, 0.5f, 12 });
		other.put({ -20, 0.5f, 14 });
		const std::string beside = body.begin("follow", "{\"entity\":" + id + ",\"seconds\":12}");
		body.run(3);
		other.put({ -20, 0.5f, 8.2f });
		const Json::Value found = body.wait(beside, 20);
		CHECK_MESSAGE(outcome(found) == "followed", said(found));
		// gone out of the world, it's lost, and said to be
		const std::string chasing = body.begin("follow", "{\"entity\":" + id + "}");
		body.run(1);
		other.put({ 30, 0.5f, 30 });
		const Json::Value lost = body.wait(chasing, 30);
		CHECK_MESSAGE(outcome(lost) == "target_lost", said(lost));
		(void)w;
		// behind it, not seen; then it speaks, and is known of where it stands
		body.put({ -20, 0.5f, -10 });
		body.ask("lookAt", at({ -20, 1, -30 }));
		other.put({ -20, 0.5f, 6 });
		body.run(1);
		body.put({ -20, 0.5f, -10 });
		body.run(1);
		const Json::Value before = body.ask("entities", R"({"kind":"player"})");
		CHECK_MESSAGE(before["result"]["entities"].size() == 0, said(before));
		Json::Value say;
		say["t"] = "say";
		say["text"] = "over here";
		other.send(say);
		body.run(1);
		const Json::Value heard = body.ask("entities", R"({"kind":"player"})");
		REQUIRE_MESSAGE(heard["result"]["entities"].size() == 1, said(heard));
		CHECK(std::abs(heard["result"]["entities"][0]["away"].asFloat() - 16) < 1);
	}

	MESSAGE("walled in, put elsewhere, dying");
	{
		laid(game, { -32, 1, -32 }, { -28, 4, -28 }, "core:stone");
		laid(game, { -31, 1, -31 }, { -29, 4, -29 }, "air");
		body.put({ -30, 0.5f, -30 });
		const Json::Value no = body.ask("goTo", at({ -20, 1, -30 }), 40);
		CHECK_MESSAGE(outcome(no) == "no_way", said(no));
		CHECK(no["result"].isMember("nearest"));
		body.put({ -20, 0.5f, 20 });
		const std::string id = body.begin("goTo", at({ 5, 1, 20 }));
		body.run(1);
		body.put({ -20, 0.5f, 35 });
		CHECK(outcome(body.wait(id, 5)) == "moved");
	}

	MESSAGE("up a wall two high, by its hands"); // (what a press of Space does, beside its being held: the body's own to send)
	{
		laid(game, { 24, 1, 28 }, { 34, 2, 36 }, "core:stone");
		body.put({ 28, 0.5f, 22 });
		const Json::Value went = body.ask("goTo", at({ 29, 3, 32 }), 40);
		ARRIVED(went, "up on it");
		CHECK(body.foot().Y > 2.3f);
	}

	MESSAGE("lava in its way");
	{
		laid(game, { -36, 0, 20 }, { -4, 0, 24 }, "core:lava_source");
		laid(game, { -12, 0, 20 }, { -11, 0, 24 }, "core:stone"); // two wide, a way over
		body.put({ -20, 0.5f, 16 });
		bool over = false; // the lava, wherever it went by
		const Json::Value went = body.ask("goTo", at({ -20, 1, 30 }), 60, [&](float) {
			const v3f f = body.foot();
			over |= f.Z > 19.5f && f.Z < 24.5f && f.X > -36.5f && f.X < -3.5f && (f.X < -12.5f || f.X > -10.5f);
		});
		ARRIVED(went, "past the lava");
		CHECK(!over);
		CHECK(body.ask("self", "{}")["result"]["health"].asInt() == 20);
	}
}

TEST_CASE("body: a fit of all that's loaded knows what's behind it, and one with no skills has none" * doctest::skip())
{
	REQUIRE(std::getenv("TERRA_LOCAL_SECRET"));
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official, .settings = { { "static_spawnpoint", "0,1,0" } } });
	game.load({ -40, -8, -40 }, { 40, 20, 40 });
	laid(game, { 6, 1, -6 }, { 12, 4, 6 }, "core:stone");
	laid(game, { 8, 1, -1 }, { 10, 3, 1 }, "air");
	game.set({ 9, 1, 0 }, "furniture:oak_chest"); // shut in the middle of it: nothing sees it
	const char *kept = std::getenv("WAYS_FOLDER");
	{
		Worn all({ .game = game, .fit = R"({"senses":{},"knows":"loaded"})", .folder = kept ? kept : game.folder() });
		all.run(5);
		const Json::Value found = all.ask("find", R"({"what":"oak chest"})");
		CHECK_MESSAGE(found["result"]["blocks"].size() == 1, said(found));
		CHECK(all.read("/position") == 0);
	}
	Worn raw({ .game = game, .fit = R"({"senses":{"imu":{}},"skills":[]})", .name = "raw", .folder = kept ? kept : game.folder() });
	raw.run(2);
	CHECK(raw.hello()["skills"].empty());
	CHECK(raw.read("/imu") > 20);
	CHECK(outcome(raw.ask("goTo", at({ 1, 1, 1 }), 5)) == "unknown_skill");
}

TEST_CASE("body: somewhere far past what it sees, round a wall 80 long, and what it costs" * doctest::skip())
{
	REQUIRE(std::getenv("TERRA_LOCAL_SECRET"));
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official, .settings = { { "static_spawnpoint", "0,1,0" } } });
	for (s16 x = 0; x < 320; x += 80)
		game.load({ (s16)(x - 20), -8, -64 }, { (s16)(x + 70), 12, 64 });
	laid(game, { 150, 1, -40 }, { 150, 4, 40 }, "core:stone");
	const char *kept = std::getenv("WAYS_FOLDER");
	Worn body({ .game = game, .fit = R"({"senses":{"position":{"rate":10}}})", .folder = kept ? kept : game.folder() });
	body.run(5);
	const auto timed = [&](const std::function<void()> &what) {
		const auto from = std::chrono::steady_clock::now();
		const double was = body.cpu();
		what();
		return (body.cpu() - was) / std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count() * 100;
	};
	const double idle = timed([&] { body.run(10); });
	Json::Value went;
	const double going = timed([&] { went = body.ask("goTo", at({ 300, 1, 0 }), 240); });
	ARRIVED(went, "300 nodes away");
	MESSAGE("a body standing ", idle, "% of a core, going ", going, "%; ", went["result"]["took"].asFloat(), " s to go 300 nodes round the wall");
}

TEST_CASE("body: one that leaves with a gun in its hands takes nobody down, itself included" * doctest::skip())
{
	// (31 Dec: a figure's gun was taken down after the figure it hung from. Whoever saw it go crashed)
	REQUIRE(std::getenv("TERRA_LOCAL_SECRET"));
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official, .settings = { { "static_spawnpoint", "0,1,0" } } });
	game.load({ -40, -8, -40 }, { 40, 20, 40 });
	const char *kept = std::getenv("WAYS_FOLDER");
	const std::string folder = kept ? kept : game.folder();
	Worn watcher({ .game = game, .name = "watcher", .folder = folder });
	Worn armed({ .game = game, .name = "armed", .folder = folder });
	armed.give("arms:m9");
	const Json::Value held = armed.ask("equip", R"({"item":"arms:m9"})");
	REQUIRE_MESSAGE(held["state"] == "succeeded", said(held));
	game.run(2);
	CHECK(armed.leave() == 0);
	game.run(2);
	const Json::Value there = watcher.ask("self", "{}", 5);
	CHECK_MESSAGE(there["state"] == "succeeded", said(there));
	CHECK(watcher.leave() == 0);
}
