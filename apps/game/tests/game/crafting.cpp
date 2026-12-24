// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Crafting (sprint 200), as a TestGame's official mods declare it: what a grid of things makes, read as the server
// reads its preview (Server::UpdateCrafting); and the workbench, a block drawn from its shape that opens the grid.
#include "tests/game/check.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/craftdef.h"
#include "src/engine/build/define/items/inventorymanager.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/itemgroup.h"
#include "src/engine/runtime/game/stations/stations.h"

using game_test::Mods;
using game_test::TestGame;
namespace worlds = game_test::worlds;

namespace {
// What the 3 × 3 grid makes, its things row by row ("" empty): "item count", or "" for nothing.
std::string made(engine::World &w, const std::vector<std::string> &grid);
// A thing for a recipe's slot: itself, or for a tag ("group:planks") the first thing that has it.
std::string standing(engine::World &w, const std::string &slot);
} // namespace

TEST_CASE("crafting: planks from a log, a workbench from planks in the 2 x 2, a door only in the 3 x 3")
{
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official });
	engine::World &w = game.world();

	// shapeless: anywhere in the grid
	CHECK(made(w, { "core:log", "", "", "", "", "", "", "", "" }) == "materials:oak_planks 4");
	CHECK(made(w, { "", "", "", "", "", "", "", "", "core:spruce_log" }) == "materials:spruce_planks 4");
	// shaped: four planks, in any 2 × 2 of the grid
	const std::string p = "materials:oak_planks";
	CHECK(made(w, { p, p, "", p, p, "", "", "", "" }) == "stations:workbench");
	CHECK(made(w, { "", "", "", "", p, p, "", p, p }) == "stations:workbench");
	CHECK(made(w, { p, p, "", p, "", "", "", "", "" }).empty());              // three isn't four
	CHECK(made(w, { p, p, "", "", "", "", p, p, "" }).empty());              // not side by side
	// six planks two across, three high: a door, which needs the bench's rows
	CHECK(made(w, { p, p, "", p, p, "", p, p, "" }) == "materials:oak_door 3");
	// furniture (sprint 201): a ring of planks a chest; two rows of three, two trapdoors; posts and rails, a gate
	CHECK(made(w, { p, p, p, p, "", p, p, p, p }) == "furniture:oak_chest");
	CHECK(made(w, { p, p, p, p, p, p, "", "", "" }) == "furniture:oak_trapdoor 2");
	CHECK(made(w, { p, "", p, p, p, p, "", "", "" }) == "furniture:oak_gate");
	const char *s = "core:stick";
	CHECK(made(w, { s, "", s, s, p, s, s, "", s }) == "furniture:oak_ladder 3");
	CHECK(made(w, { p, "", "", p, p, p, s, "", s }) == "furniture:oak_chair 2");
	CHECK(made(w, { "materials:spruce_planks", "", "", "materials:spruce_planks", "materials:spruce_planks", "materials:spruce_planks", s, "", s }) == "furniture:spruce_chair 2");
	// (sprint 201) a tag takes any wood's planks; the chains from the world to a bed and a kiln
	const char *b = "materials:birch_planks";
	CHECK(made(w, { "core:birch_log", "", "", "", "", "", "", "", "" }) == "materials:birch_planks 4");
	CHECK(made(w, { b, b, "", b, b, "", "", "", "" }) == "stations:workbench");
	CHECK(made(w, { b, "", "", b, "", "", "", "", "" }) == "core:stick 4");
	const char *f = "core:flax_fibre", *t = "materials:thread", *l = "materials:linen";
	CHECK(made(w, { f, f, f, "", "", "", "", "", "" }) == "materials:thread");
	CHECK(made(w, { t, t, "", t, t, "", "", "", "" }) == "materials:linen");
	CHECK(made(w, { l, "materials:red_dye", "", "", "", "", "", "", "" }) == "materials:linen_red");
	CHECK(made(w, { l, l, l, b, b, b, "", "", "" }) == "furniture:birch_bed");
	CHECK(made(w, { l, l, l, b, p, b, "", "", "" }).empty());                 // one wood to a bed
	CHECK(made(w, { "materials:linen_red", l, l, p, p, p, "", "", "" }) == "furniture:oak_bed");   // any linen
	const char *c = "core:clay";
	CHECK(made(w, { c, c, c, c, "", c, c, c, c }) == "stations:kiln");
	CHECK(made(w, { c, "", "", "", "", "", "", "", "" }) == "materials:clay_lump 4");
	// a stack in the grid makes the same: one of each is used a craft
	CHECK(made(w, { "core:log", "", "", "", "", "", "", "", "" }) == made(w, { "", "core:log", "", "", "", "", "", "", "" }));
}

TEST_CASE("every recipe the official mods declare makes what it says, its things laid in the grid")
{
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official });
	engine::World &w = game.world();
	std::set<std::string> names;
	w.defs.idef()->getAll(names);
	size_t walked = 0;
	for (const std::string &name : names) {
		CraftOutput out(name, 0);
		for (const CraftDefinition *def : w.defs.getCraftDefManager()->getCraftRecipes(out, &w.defs)) {
			const CraftInput in = def->getInput(out, &w.defs);
			const u32 width = in.width ? in.width : 3; // shapeless: laid in order
			REQUIRE(width <= 3);
			std::vector<std::string> grid(9);
			for (size_t i = 0; i < in.items.size(); i++)
				if (!in.items[i].name.empty())
					grid.at(i / width * 3 + i % width) = standing(w, in.items[i].name);
			CraftInput laid = in;
			const std::string says = def->getOutput(laid, &w.defs).item;
			INFO(def->dump());
			CHECK(made(w, grid) == says);
			walked++;
		}
	}
	CHECK(walked > 250); // sprint 201's catalogue, every wood (294 then)
}

TEST_CASE("the workbench: drawn from its shape, a station that opens the grid, the 2 x 2 always taking things")
{
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official });
	const ContentFeatures &f = game.world().defs.ndef()->get("stations:workbench");
	CHECK(f.drawtype == NDT_MESH);
	CHECK(f.station == ContentFeatures::Station::CRAFTING);
	CHECK(f.rightclickable);
	CHECK(f.param_type_2 == CPT2_4DIR);

	// without one open, the grid takes things only in the inventory's top-left 2 × 2
	const stations::Stations none;
	for (const s32 i : { 0, 1, 3, 4 })
		CHECK(none.takes("alice", i));
	for (const s32 i : { -1, 2, 5, 6, 7, 8 })
		CHECK_FALSE(none.takes("alice", i));
}

namespace {

std::string made(engine::World &w, const std::vector<std::string> &grid)
{
	IItemDefManager *idef = w.defs.idef();
	Inventory inv(idef);
	InventoryList *craft = inv.addList("craft", 9);
	craft->setWidth(3);
	for (u32 i = 0; i < grid.size(); i++)
		if (!grid[i].empty())
			craft->changeItem(i, ItemStack(grid[i], 1, 0, idef));
	ItemStack out;
	std::vector<ItemStack> replacements;
	getCraftingResult(&inv, out, replacements, false, &w.defs);
	return out.empty() ? "" : out.getItemString(false);
}

std::string standing(engine::World &w, const std::string &slot)
{
	if (!slot.starts_with("group:"))
		return slot;
	std::set<std::string> names;
	w.defs.idef()->getAll(names);
	for (const std::string &name : names)
		if (itemgroup_get(w.defs.idef()->get(name).groups, slot.substr(6)))
			return name;
	FAIL("nothing has the tag " << slot);
	return "";
}

} // namespace
