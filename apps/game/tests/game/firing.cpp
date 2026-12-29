// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Firing (sprint 201), as a TestGame's official mods declare it: a kiln burns its fuel piece by piece and fires what's
// in it over its seconds, caught up whenever it's looked at; it fires only what's a kiln's to fire, and stops when its
// fuel's gone, or there's nothing left to fire.
#include "tests/game/check.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/content/nodemetadata.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/game/firing/firing.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/server/server.h"

using game_test::Mods;
using game_test::TestGame;
namespace worlds = game_test::worlds;

namespace {
constexpr v3s16 AT{ 0, 2, 0 };
} // namespace

TEST_CASE("a kiln fires clay bricks while its logs burn, caught up when it's looked at, and stops when they're gone")
{
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official });
	engine::World &w = game.world();
	game.load({ -2, 0, -2 }, { 2, 4, 2 });
	CHECK(w.nodes->get("stations:kiln").station == ContentFeatures::Station::KILN);
	CHECK(w.nodes->get("stations:furnace").station == ContentFeatures::Station::FURNACE);
	REQUIRE(game.server().terra().firing);
	const firing::Firing &firing = *game.server().terra().firing;
	IItemDefManager &idef = *game.server().getItemDefManager();

	// a kiln as the engine keeps one: its three lists, three bricks in it and a log under them
	game.set(AT, "stations:kiln");
	Map &map = w.env->getMap();
	NodeMetadata *meta = new NodeMetadata(w.items.get());
	REQUIRE(map.setNodeMetadata(AT, meta));
	Inventory *inv = meta->getInventory();
	for (const char *list : firing::Firing::LISTS)
		inv->addList(list, 1);
	InventoryList &in = *inv->getList("fire_in"), &fuel = *inv->getList("fuel"), &out = *inv->getList("fire_out");
	in.changeItem(0, ItemStack("materials:clay_brick", 3, 0, &idef));
	fuel.changeItem(0, ItemStack("core:log", 1, 0, &idef));

	// looked at first, it lights: the log taken, nothing fired yet
	firing::Firing::Glow glow = firing.tend(map, idef, AT, firing::Oven::KILN, 100);
	CHECK(fuel.getItem(0).empty());
	CHECK(glow.burn == doctest::Approx(1));
	CHECK(glow.fired == doctest::Approx(0));

	// 25 s on: the log's 15 s fired one brick (10 s) and half the next, then went out
	glow = firing.tend(map, idef, AT, firing::Oven::KILN, 125);
	CHECK(out.getItem(0).getItemString(false) == "materials:fired_brick");
	CHECK(in.getItem(0).count == 2);
	CHECK(glow.burn == doctest::Approx(0));
	CHECK(glow.fired == doctest::Approx(0.5));

	// cold, time passing fires nothing
	firing.tend(map, idef, AT, firing::Oven::KILN, 400);
	CHECK(out.getItem(0).count == 1);

	// another log: the half-fired brick and the last one fired, and with nothing left in it, it stops
	fuel.changeItem(0, ItemStack("core:log", 1, 0, &idef));
	firing.tend(map, idef, AT, firing::Oven::KILN, 400);
	glow = firing.tend(map, idef, AT, firing::Oven::KILN, 500);
	CHECK(out.getItem(0).getItemString(false) == "materials:fired_brick 3");
	CHECK(in.getItem(0).empty());
	CHECK(glow.fired == doctest::Approx(0));

	// iron ore isn't a kiln's to smelt: its fuel's left alone
	in.changeItem(0, ItemStack("core:ore_iron", 1, 0, &idef));
	fuel.changeItem(0, ItemStack("core:log", 1, 0, &idef));
	firing.tend(map, idef, AT, firing::Oven::KILN, 600);
	firing.tend(map, idef, AT, firing::Oven::KILN, 700);
	CHECK(in.getItem(0).getItemString(false) == "core:ore_iron");
	CHECK(fuel.getItem(0).count == 1);
	// a furnace's it is, once what the kiln made's taken out (with nowhere to put it, an oven waits)
	firing.tend(map, idef, AT, firing::Oven::FURNACE, 700);
	CHECK(in.getItem(0).getItemString(false) == "core:ore_iron");
	out.clearItems();
	firing.tend(map, idef, AT, firing::Oven::FURNACE, 700);
	firing.tend(map, idef, AT, firing::Oven::FURNACE, 720);
	CHECK(in.getItem(0).empty());
	CHECK(out.getItem(0).getItemString(false) == "materials:iron_ingot");
}

TEST_CASE("the world's own ore smelts, and a crucible's charge pours an ingot for each that went in")
{
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official });
	engine::World &w = game.world();
	game.load({ -2, 0, -2 }, { 2, 4, 2 });
	const firing::Firing &firing = *game.server().terra().firing;
	IItemDefManager &idef = *game.server().getItemDefManager();
	const auto fired = [&](const char *what) {
		game.set(AT, "stations:furnace");
		NodeMetadata *meta = new NodeMetadata(w.items.get());
		REQUIRE(w.env->getMap().setNodeMetadata(AT, meta));
		Inventory *inv = meta->getInventory();
		for (const char *list : firing::Firing::LISTS)
			inv->addList(list, 1);
		inv->getList("fire_in")->changeItem(0, ItemStack(what, 1, 0, &idef));
		inv->getList("fuel")->changeItem(0, ItemStack("materials:charcoal", 4, 0, &idef));
		firing.tend(w.env->getMap(), idef, AT, firing::Oven::FURNACE, 100);
		firing.tend(w.env->getMap(), idef, AT, firing::Oven::FURNACE, 200);
		return inv->getList("fire_out")->getItem(0).getItemString(false);
	};
	CHECK(fired("core:iron_ore") == "materials:iron_ingot"); // (as the generator places it: mapgen_ore_iron)
	CHECK(fired("core:ore_iron") == "materials:iron_ingot");
	CHECK(fired("core:copper_ore") == "materials:copper_ingot");
	CHECK(fired("materials:bronze_charge") == "materials:bronze_ingot 8");
	CHECK(fired("materials:stainless_steel_charge") == "materials:stainless_steel_ingot 8");
}
