// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// What a body does with its hands, and what's done to it (sprint 210): each skill, sense and reflex over a TestGame's
// ground, by the pipe a mind has; the same deeds by muscles alone, with no skill at all; and each happening at both its
// levels, numbers and words, saying one thing. Skipped unless asked: tests/checks/body.sh.
#include "tests/game/check.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/game/pointing/pointedthing.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "tests/game/worn.h"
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
std::string place(v3s16 n) { return "[" + std::to_string(n.X) + "," + std::to_string(n.Z) + "," + std::to_string(n.Y) + "]"; }
std::string outcome(const Json::Value &v) { return v["result"]["outcome"].asString(); }
#define CAME_TO(v, what) CHECK_MESSAGE(outcome(v) == what, said(v))

void laid(TestGame &game, v3s16 a, v3s16 b, const std::string &name)
{
	for (s16 x = a.X; x <= b.X; x++)
		for (s16 y = a.Y; y <= b.Y; y++)
			for (s16 z = a.Z; z <= b.Z; z++)
				game.set({ x, y, z }, name);
}

void hatched(TestGame &game, v3s16 at, const std::string &egg)
{
	engine::World &w = game.world();
	ItemStack one(egg, 1, 0, w.defs.idef());
	const v3s16 under = at - v3s16(0, 1, 0);
	const PointedThing floor(under, at, under, v3f(at.X, at.Y - 0.5f, at.Z), v3f(0, 1, 0), 0, 1, PointabilityType::POINTABLE);
	REQUIRE(interact::place(w, nullptr, one, floor));
}

void emptied(Worn &body)
{
	InventoryList *main = body.sao()->getPlayer()->inventory.getList("main");
	for (u32 i = 0; i < main->getSize(); i++)
		main->changeItem(i, ItemStack());
}

TestGame field()
{
	REQUIRE_MESSAGE(std::getenv("TERRA_LOCAL_SECRET"), "TERRA_LOCAL_SECRET: the run's secret, the body joins by");
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official, .settings = { { "static_spawnpoint", "0,1,0" } },
			.world_mt = { { "enable_damage", "true" } } });
	game.load({ -40, -8, -40 }, { 40, 20, 40 });
	return game;
}

std::string folder(TestGame &game)
{
	const char *kept = std::getenv("WAYS_FOLDER");
	return kept ? kept : game.folder();
}

} // namespace

TEST_CASE("body: with its hands, by its skills" * doctest::skip())
{
	TestGame game = field();
	Worn body({ .game = game, .fit = R"({"senses":{"position":{},"things":{},"around":{},"held":{}},"knows":"seen"})", .name = "deeds", .folder = folder(game) });
	body.run(3);

	MESSAGE("dig, and what it gives picked up");
	{
		laid(game, { 0, 1, 4 }, { 2, 1, 4 }, "core:dirt");
		body.put({ 0, 0.5f, 0 });
		body.ask("lookAt", "{\"at\":" + place({ 1, 1, 4 }) + "}");
		body.run(1);
		Json::Value dug = body.ask("dig", "{\"at\":" + place({ 1, 1, 4 }) + "}", 40);
		CAME_TO(dug, "dug");
		CHECK(game.node({ 1, 1, 4 }) == "air");
		CHECK_MESSAGE(!dug["result"]["gained"].empty(), said(dug));
		CHECK(body.has("core:dirt") >= 1);
		dug = body.ask("dig", R"({"what":"core:dirt","count":2})", 60);
		CAME_TO(dug, "dug");
		CHECK(body.has("core:dirt") >= 3);
		CHECK_MESSAGE(body.read("/things") >= 1, "gained, and not told of it");
	}

	MESSAGE("the best tool it has for it");
	{
		laid(game, { 8, 1, 0 }, { 8, 1, 0 }, "core:stone");
		body.give("tools:iron_shortsword");
		body.give("tools:iron_pickaxe");
		body.put({ 5, 0.5f, 0 });
		const Json::Value dug = body.ask("dig", "{\"at\":" + place({ 8, 1, 0 }) + "}", 40);
		CAME_TO(dug, "dug");
		CHECK_MESSAGE(dug["result"]["gained"]["core:stone"] == 1, said(dug));
		CHECK_MESSAGE(body.ask("entities", R"({"kind":"item"})")["result"]["count"] == 0, "what it's picked up is still lying there, as it knows");
		CHECK(body.ask("self", "{}")["result"]["holding"] == "tools:iron_pickaxe");
	}

	MESSAGE("place: where it's told, and by itself");
	{
		body.give("core:stone", 5);
		body.put({ 0, 0.5f, -10 });
		Json::Value put = body.ask("place", "{\"item\":\"core:stone\",\"at\":" + place({ 0, 1, -13 }) + "}", 30);
		CAME_TO(put, "placed");
		CHECK(game.node({ 0, 1, -13 }) == "core:stone");
		put = body.ask("place", "{\"item\":\"core:stone\",\"at\":" + place({ 0, 2, -13 }) + "}", 30);
		CAME_TO(put, "placed");
		CHECK(game.node({ 0, 2, -13 }) == "core:stone");
		CAME_TO(body.ask("place", "{\"item\":\"core:stone\",\"at\":" + place({ 0, 2, -13 }) + "}", 30), "taken");
		CAME_TO(body.ask("place", R"({"item":"core:stone"})", 30), "placed");
		CAME_TO(body.ask("place", R"({"item":"furniture:oak_bed"})", 30), "has_none");
	}

	MESSAGE("craft: planks, sticks, a workbench, and at it a tool");
	{
		body.give("core:log", 6);
		body.put({ 0, 0.5f, 10 });
		Json::Value made = body.ask("craft", R"({"item":"oak planks","count":16})", 20);
		CAME_TO(made, "made");
		CHECK(body.has("materials:oak_planks") == 16);
		CAME_TO(body.ask("craft", R"({"item":"core:stick","count":8})", 20), "made");
		CAME_TO(body.ask("craft", R"({"item":"workbench"})", 20), "made");
		Json::Value no = body.ask("craft", R"({"item":"oak chest"})", 20);
		CAME_TO(no, "needs_bench");
		CAME_TO(body.ask("place", R"({"item":"workbench"})", 30), "placed");
		body.run(1);
		const Json::Value how = body.ask("recipes", R"({"item":"stone pickaxe"})", 10);
		CHECK_MESSAGE(how["result"]["count"].asInt() >= 1, said(how));
		const Json::Value wooden = body.ask("recipes", R"({"item":"wooden shovel"})", 10);
		CHECK_MESSAGE(wooden["result"]["count"].asInt() >= 1, said(wooden));
		made = body.ask("craft", R"({"item":"oak chest"})", 40);
		CAME_TO(made, "made");
		CHECK(body.has("furniture:oak_chest") == 1);
		no = body.ask("craft", R"({"item":"gold sword"})", 20);
		CHECK_MESSAGE((outcome(no) == "missing" && !no["result"]["missing"].empty()), said(no));
	}

	MESSAGE("a chest: put in, taken out, and what was in it remembered");
	{
		CAME_TO(body.ask("place", R"({"item":"oak chest"})", 30), "placed");
		body.run(1);
		const int had = body.has("core:stick");
		REQUIRE(had > 3);
		Json::Value put = body.ask("put", R"({"item":"stick","count":3})", 40);
		CAME_TO(put, "put");
		CHECK(body.has("core:stick") == had - 3);
		CHECK_MESSAGE(put["result"]["holds"]["core:stick"] == 3, said(put));
		const Json::Value known = body.ask("places", "{}");
		CHECK_MESSAGE((known["result"]["stores"].size() == 1 && known["result"]["stores"][0]["holds"]["core:stick"] == 3), said(known));
		CAME_TO(body.ask("take", R"({"item":"stick"})", 40), "taken");
		CHECK(body.has("core:stick") == had);
	}

	MESSAGE("a kiln: in, fuelled, waited for and out");
	{
		body.put({ -10, 0.5f, 10 });
		game.set({ -10, 1, 14 }, "stations:kiln");
		body.give("materials:clay_brick", 2);
		body.give("core:log", 4);
		body.ask("lookAt", "{\"at\":" + place({ -10, 1, 14 }) + "}");
		body.run(1);
		const Json::Value fired = body.ask("smelt", R"({"item":"fired brick","count":2})", 60);
		CAME_TO(fired, "made");
		CHECK(body.has("materials:fired_brick") == 2);
	}

	MESSAGE("equip, drop and pickUp; a place remembered");
	{
		CAME_TO(body.ask("equip", R"({"item":"iron sword"})"), "holding");
		CAME_TO(body.ask("drop", R"({"item":"stick","count":2})"), "dropped");
		body.run(1);
		CAME_TO(body.ask("pickUp", "{}", 30), "picked_up");
		// what's out of its sight and known of is turned to, not passed over
		CAME_TO(body.ask("drop", R"({"item":"stick","count":2})"), "dropped");
		body.run(1);
		body.ask("lookAt", "{\"at\":" + place({ -10, 1, 14 }) + "}");
		body.run(3);
		body.ask("lookAt", "{\"at\":" + place({ -10, 9, 2 }) + "}");
		body.run(3);
		CAME_TO(body.ask("pickUp", R"({"what":"sticks"})", 30), "picked_up");
		CHECK(body.ask("remember", R"({"name":"home"})")["state"] == "succeeded");
		body.put({ -10, 0.5f, -10 });
		const Json::Value went = body.ask("goTo", R"({"place":"home"})", 60);
		CAME_TO(went, "arrived");
	}
}

TEST_CASE("body: attacked, it's told, and fights, runs or lets it as it's been set" * doctest::skip())
{
	TestGame game = field();
	Worn body({ .game = game, .fit = R"({"senses":{"pain":{},"hurt":{},"around":{},"sounds":{},"interoception":{}},"knows":"seen"})", .name = "fighter", .folder = folder(game) });
	body.run(3);
	body.give("tools:iron_shortsword");

	MESSAGE("both levels of one hurt");
	hatched(game, { 0, 1, 6 }, "fauna:zombie_egg");
	body.ask("lookAt", "{\"at\":" + place({ 0, 1, 6 }) + "}");
	body.run(9);
	REQUIRE_MESSAGE(body.read("/hurt") > 0, "a zombie at six metres never struck it");
	{
		CHECK(body.read("/pain") == body.read("/hurt"));
		const Json::Value pain = body.readings("/pain").front(), hurt = body.readings("/hurt").front();
		CHECK_MESSAGE(pain["v"][0].asFloat() * 20 == doctest::Approx(hurt["text"]["lost"].asFloat()).epsilon(0.02), said(pain), said(hurt));
		CHECK_MESSAGE(hurt["text"]["by"].asString().find("zombie") != std::string::npos, said(hurt));
		CHECK(body.read("/around") > 0);
		CHECK_MESSAGE(body.readings("/around").back()["text"]["threats"].size() >= 1, said(body.readings("/around").back()));
	}

	MESSAGE("nothing's done of itself till it's turned on; then it is");
	{
		CHECK(body.read("/reflexes") == 0);
		body.sao()->setHP(20, PlayerHPChangeReason(PlayerHPChangeReason::SET_HP));
		CHECK(body.ask("reflexes", R"({"on":["fight"]})")["state"] == "succeeded");
		body.run(15);
		REQUIRE(body.read("/reflexes") >= 2);
		CHECK_MESSAGE(body.readings("/reflexes").back()["text"]["outcome"] == "killed", said(body.readings("/reflexes").back()));
		body.ask("reflexes", R"({"off":["fight"]})");
	}

	MESSAGE("a skill waits while a reflex acts, and goes on");
	{
		body.sao()->setHP(20, PlayerHPChangeReason(PlayerHPChangeReason::SET_HP));
		body.put({ -10, 0.5f, -10 });
		body.ask("reflexes", R"({"on":["fight"]})");
		hatched(game, { 0, 1, -10 }, "fauna:zombie_egg");
		const Json::Value went = body.ask("goTo", R"({"at":[14,-10]})", 60);
		CAME_TO(went, "arrived");
		body.ask("reflexes", R"({"off":["fight"]})");
	}

	MESSAGE("told to, it fights; and runs");
	{
		body.sao()->setHP(20, PlayerHPChangeReason(PlayerHPChangeReason::SET_HP));
		body.put({ 10, 0.5f, 10 });
		body.ask("lookAt", "{\"at\":" + place({ 10, 1, 16 }) + "}");
		hatched(game, { 10, 1, 17 }, "fauna:zombie_egg");
		body.run(1);
		CAME_TO(body.ask("attack", "{}", 60), "killed");
		body.put({ 10, 0.5f, 10 });
		body.ask("lookAt", "{\"at\":" + place({ 10, 1, 16 }) + "}");
		hatched(game, { 10, 1, 18 }, "fauna:zombie_egg");
		body.run(1);
		const Json::Value fled = body.ask("flee", R"({"clear":14})", 90);
		CHECK_MESSAGE((outcome(fled) == "clear" || outcome(fled) == "followed"), said(fled));
	}
}

TEST_CASE("body: with a gun it shoots, from where the gun's good, and loads it" * doctest::skip())
{
	TestGame game = field();
	Worn body({ .game = game, .fit = R"({"senses":{"position":{"rate":10}},"knows":"seen"})", .name = "gunner", .folder = folder(game) });
	body.run(3);
	// each kind of trigger; their magazines empty, as a gun's made
	struct Armed { std::string gun, round; int rounds; };
	for (const auto &[gun, round, rounds] : { Armed{ "arms:m9", "arms:9mm", 60 }, Armed{ "arms:ak47", "arms:762x39", 60 }, Armed{ "arms:m16a1", "arms:556_nato", 60 },
			Armed{ "arms:kar98k", "arms:792_mauser", 20 }, Armed{ "arms:remington_870", "arms:12_gauge", 20 }, Armed{ "arms:longbow", "arms:arrow", 20 } }) {
		CAPTURE(gun);
		emptied(body);
		body.sao()->setHP(20, PlayerHPChangeReason(PlayerHPChangeReason::SET_HP));
		body.give("tools:iron_shortsword");
		body.give(gun);
		body.give(round, (u16)rounds);
		body.put({ 0, 0.5f, -14 });
		body.ask("lookAt", "{\"at\":" + place({ 0, 1, 6 }) + "}");
		hatched(game, { 0, 1, 4 }, "fauna:zombie_egg");
		body.run(1);
		const Json::Value shot = body.ask("attack", "{}", 60);
		CAME_TO(shot, "killed");
		MESSAGE(gun, ": ", rounds - body.has(round), " rounds taken; ", said(shot));
		CHECK(body.has(round) < rounds);
		CHECK(body.sao()->getHP() == 20); // it never got near
	}

	MESSAGE("its last round gone, it takes up its sword");
	{
		emptied(body);
		body.give("tools:iron_shortsword");
		body.give("arms:longbow"); // (an arrow alone never kills one)
		body.give("arms:arrow", 1);
		bool sword = false;
		body.sao()->setHP(20, PlayerHPChangeReason(PlayerHPChangeReason::SET_HP));
		body.put({ 0, 0.5f, -14 });
		body.ask("lookAt", "{\"at\":" + place({ 0, 1, 6 }) + "}");
		hatched(game, { 0, 1, -4 }, "fauna:zombie_egg");
		body.run(1);
		const Json::Value fought = body.ask("attack", "{}", 60, [&](float) {
			ItemStack held;
			sword |= body.sao()->getWieldedItem(&held).name == "tools:iron_shortsword";
		});
		CAME_TO(fought, "killed");
		CHECK(sword);
		CHECK(body.has("arms:arrow") == 0);
	}
}

TEST_CASE("body: with only signals and muscles it digs, places, crafts and fights" * doctest::skip())
{
	TestGame game = field();
	Worn body({ .game = game,
		.fit = R"({"senses":{"imu":{},"contact":{},"joints":{},"joint_speeds":{},"touch":{},"pain":{},"held":{},"slots":{},"interoception":{}},"skills":[],"reflexes":[],"memory":false})",
		.name = "raw", .folder = folder(game) });
	body.run(3);
	CHECK(body.hello()["skills"].empty());
	CHECK(body.read("/reflexes") == 0);

	MESSAGE("touch, and every joint's speed");
	{
		REQUIRE(!body.readings("/touch").empty());
		CHECK_MESSAGE(body.readings("/touch").back()["v"][0].asFloat() == 1, said(body.readings("/touch").back()));
		CHECK(body.readings("/joint_speeds").back()["v"].size() == body.readings("/joints").back()["v"].size());
	}

	MESSAGE("dug: looking down, the button held");
	{
		body.give("tools:iron_pickaxe");
		const std::string under = game.node({ 0, 0, 0 });
		body.put({ 0, 0.5f, 0 });
		body.hold("/look", "[0,3]", 0.8f); // (rad/s, about y, the body's left: down)
		body.hold("/hands", "[1,0,0,0]", 6);
		CHECK_MESSAGE(game.node({ 0, 0, 0 }) == "air", under, " still there");
	}

	MESSAGE("a log in the grid, planks out of it");
	{
		body.give("core:log", 1);
		int slot = -1;
		const InventoryList *main = body.sao()->getPlayer()->inventory.getList("main");
		for (u32 i = 0; i < main->getSize(); i++)
			if (main->getItem(i).name == "core:log")
				slot = (int)i;
		// main → craft, then made → main
		body.command("/items", "[0," + std::to_string(slot) + ",1,0,1]");
		body.run(0.6f);
		body.command("/items", "[2,0,0,-1,1]");
		body.run(0.6f);
		CHECK_MESSAGE(body.has("materials:oak_planks") == 4, "refused: ", body.refused().empty() ? "" : said(body.refused().back()));
		body.command("/hold", "[3]");
		body.run(0.6f);
		CHECK(body.readings("/held").back()["v"][0].asFloat() == 3);
	}

	MESSAGE("a blow, felt; and one given");
	{
		body.put({ 20, 0.5f, 20 });
		hatched(game, { 20, 1, 23 }, "fauna:zombie_egg");
		body.run(6);
		CHECK(body.read("/pain") > 0);
	}
}

TEST_CASE("body: it hears, in stereo and in words" * doctest::skip())
{
	TestGame game = field();
	Worn body({ .game = game, .fit = R"({"senses":{"hearing":{"rate":5},"sounds":{}},"skills":[]})", .name = "ears", .folder = folder(game) });
	body.run(4);
	CHECK_MESSAGE(body.read("/hearing") >= 10, "stretches of sound: ", body.read("/hearing"));
	// its own feet
	body.hold("/legs", "[1,0,0,0,0,0,0]", 2);
	REQUIRE(!body.readings("/hearing").empty());
	const Json::Value ref = body.readings("/hearing").back()["ref"];
	CHECK_MESSAGE(ref["mime"] == "audio/wav", said(body.readings("/hearing").back()));
}

TEST_CASE("body: it makes a way where there's none: digs out, builds up, and bridges" * doctest::skip())
{
	TestGame game = field();
	Worn body({ .game = game, .fit = R"({"senses":{"position":{}},"knows":"seen"})", .name = "maker", .folder = folder(game) });
	body.run(3);
	const auto to = [](v3s16 at, const std::string &may) { return "{\"at\":" + place(at) + ",\"within\":0.7,\"may\":" + may + "}"; };

	MESSAGE("shut in a box of stone");
	{
		laid(game, { -3, 1, -3 }, { 3, 4, 3 }, "core:stone");
		laid(game, { -1, 1, -1 }, { 1, 3, 1 }, "air");
		body.give("tools:iron_pickaxe");
		body.put({ 0, 0.5f, 0 });
		body.run(1);
		CAME_TO(body.ask("goTo", to({ 0, 1, 8 }, "[]"), 60), "no_way");
		const Json::Value went = body.ask("goTo", to({ 0, 1, 8 }, R"(["dig"])"), 90);
		CAME_TO(went, "arrived");
		CHECK_MESSAGE((went["result"]["dug"].asInt() >= 2 && went["result"]["dug"].asInt() <= 6), said(went));
	}

	MESSAGE("a table of rock five high, and blocks to get up it by");
	{
		laid(game, { 18, 1, -2 }, { 22, 5, 2 }, "core:stone");
		body.give("core:stone", 12);
		body.put({ 14, 0.5f, 0 });
		body.run(1);
		const Json::Value went = body.ask("goTo", to({ 20, 6, 0 }, R"(["build"])"), 120);
		CAME_TO(went, "arrived");
		CHECK_MESSAGE(went["result"]["built"].asInt() >= 3, said(went));
		CHECK(body.foot().Y > 5);
	}

	MESSAGE("a chasm seven across");
	{
		laid(game, { -26, -7, -39 }, { -20, 0, 39 }, "air");
		body.give("core:stone", 12);
		body.put({ -17, 0.5f, 0 });
		body.run(1);
		const Json::Value went = body.ask("goTo", to({ -29, 1, 0 }, R"(["build"])"), 180);
		CAME_TO(went, "arrived");
		CHECK_MESSAGE(went["result"]["built"].asInt() >= 4, said(went));
	}

	MESSAGE("and what's been made isn't dug through");
	{
		laid(game, { -3, 1, 17 }, { 3, 4, 23 }, "materials:oak_planks");
		laid(game, { -1, 1, 19 }, { 1, 3, 21 }, "air");
		body.put({ 0, 0.5f, 20 });
		body.run(1);
		const Json::Value went = body.ask("goTo", to({ 0, 1, 28 }, R"(["dig"])"), 120);
		CHECK_MESSAGE((outcome(went) == "no_way" || went["result"]["dug"].asInt() > 0), said(went)); // (under it's fair)
		CHECK(game.node({ 0, 1, 22 }) == "materials:oak_planks");
	}
}

TEST_CASE("body: on a planet, from nothing to a tool: a tree found and felled, planks, a bench, a pick" * doctest::skip())
{
	REQUIRE(std::getenv("TERRA_LOCAL_SECRET"));
	TestGame game = TestGame::boot({ .world = worlds::Planet{ .code = "TF30.dGVycmE" }, .mods = Mods::Official });
	const v3s16 spawn = game.spawn();
	const v3s16 reach(48, 32, 48);
	game.keep(spawn - reach, spawn + reach);
	game.load(spawn - reach, spawn + reach);
	Worn body({ .game = game, .fit = R"({"senses":{"things":{}},"knows":"seen"})", .name = "settler", .folder = folder(game) });
	body.run(6);
	body.ask("reflexes", R"({"on":["air"]})");

	Json::Value found = body.ask("explore", R"({"for":"tag:log","far":120})", 200);
	CAME_TO(found, "found");
	Json::Value dug = body.ask("dig", R"({"what":"tag:log","count":3})", 240);
	CHECK_MESSAGE((outcome(dug) == "dug" || outcome(dug) == "dug_some"), said(dug));
	// (a sapling gives a log, a grown tree six: on till there's enough)
	for (int trees = 0; trees < 5 && dug["result"]["gained"]["core:log"].asInt() < 3 && body.has("core:log") < 3; trees++)
		dug = body.ask("dig", R"({"what":"tag:log","count":3})", 240);
	REQUIRE_MESSAGE(body.has("core:log") >= 3, said(dug));
	CAME_TO(body.ask("craft", R"({"item":"planks","count":8})", 30), "made");
	CAME_TO(body.ask("craft", R"({"item":"stick","count":4})", 30), "made");
	CAME_TO(body.ask("craft", R"({"item":"workbench"})", 30), "made");
	CAME_TO(body.ask("place", R"({"item":"workbench"})", 30), "placed");
	body.run(1);
	const Json::Value made = body.ask("craft", R"({"item":"wood shovel"})", 60);
	CAME_TO(made, "made");
}
