// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Tools at work (sprint 204): rock's as hard as it's strong, a tool short of it slower and sooner worn, never stopped;
// worn out it breaks and whoever held it's told; a scythe mows what's ripe about it; shears take a fleece and leave
// the sheep, and a knife all a kill has.
#include "tests/game/check.h"

#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/defs.h"
#include "src/engine/build/define/forms/forms.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/tool.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/game/creatures/creatures.h"
#include "src/engine/runtime/game/crops/crops.h"
#include "src/engine/runtime/game/cut/cuts.h"
#include "src/engine/runtime/game/field/field.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/game/wear/wear.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include <algorithm>

using game_test::TestWorld;
namespace worlds = game_test::worlds;

namespace {

const v3s16 O(0, 10, 0);

// A tool of a form in a material, made as a mod's is; its name.
std::string tool(engine::World &w, const std::string &form, const std::string &material);
void hold(engine::World &w, PlayerSAO &who, const std::string &item, u16 wear = 0);
ItemStack held(PlayerSAO &who);
// What a held tool makes of a block: how long, and how much of it that takes.
DigParams digging(engine::World &w, const std::string &tool, const std::string &block);
bool toldOf(const TestWorld &world, const std::string &what);
// The plants kept on a ground node.
int plantsOn(engine::World &w, v3s16 p);

} // namespace

TEST_CASE("rock's as hard to dig as it's strong: a pick short of it's slower and sooner worn, never stopped")
{
	TestWorld world = TestWorld::boot({});
	engine::World &w = world.world();
	const auto level = [&](const char *block) { return itemgroup_get(w.nodes->get(block).groups, "level"); };
	CHECK(level("core:chalk") == 1);
	CHECK(level("core:shale") == 1);
	CHECK(level("core:limestone") == 2);
	CHECK(level("core:granite") == 3);
	CHECK(level("core:basalt") == 3);
	CHECK(level("core:dirt") == 0);
	const std::string stone = tool(w, "pickaxe", "stone"), bronze = tool(w, "pickaxe", "bronze"), steel = tool(w, "pickaxe", "steel");
	// a stone pick is right for limestone, and labours at granite; bronze goes through it
	const DigParams soft = digging(w, stone, "core:marble"), hard = digging(w, stone, "core:diorite");
	REQUIRE(soft.diggable);
	REQUIRE(hard.diggable);
	CHECK(hard.time > 2.4f * soft.time);
	CHECK(hard.wear >= 2 * soft.wear);
	CHECK(digging(w, bronze, "core:diorite").time < 0.4f * hard.time);
	CHECK(digging(w, steel, "core:diorite").time < digging(w, bronze, "core:diorite").time);
	CHECK(digging(w, "", "core:granite").diggable); // by hand, slowly, for a first stone
}

TEST_CASE("a tool wears as it digs, breaks at its end, and whoever held it is told; nothing in creative")
{
	TestWorld world = TestWorld::boot({ .world = worlds::Flat{} });
	engine::World &w = world.world();
	world.load(O - v3s16(16, 16, 16), O + v3s16(16, 16, 16));
	PlayerSAO &ann = world.join("ann", v3f(0, 10, 0));
	const std::string pick = tool(w, "pickaxe", "flint");
	hold(w, ann, pick);
	const v3s16 rock = O + v3s16(1, 0, 0);
	world.set(rock, "core:limestone");
	REQUIRE(interact::dig(w, &ann, rock));
	const u16 once = held(ann).wear;
	CHECK(once > 0);
	world.set(rock, "core:granite");
	REQUIRE(interact::dig(w, &ann, rock));
	CHECK(held(ann).wear > 3 * once); // the first, and granite's three
	// a quarter carved out of a block takes a sixty-fourth of what the whole does
	world.set(rock, "core:limestone");
	hold(w, ann, pick);
	Json::Value carve;
	for (const int at : { rock.X * 16, rock.Y * 16 + 12, rock.Z * 16 })
		carve["at"].append(at);
	carve["size"] = 4;
	w.terra->cuts->carve(w, &ann, carve);
	CHECK(held(ann).wear > 0);
	CHECK(held(ann).wear <= once / 32);

	hold(w, ann, pick, 65535);
	wear::use(w, ann, 1);
	CHECK(held(ann).empty());
	CHECK(toldOf(world, "broke"));
	w.people.creative = [](PlayerSAO *) { return true; };
	hold(w, ann, pick);
	wear::use(w, ann, 1);
	CHECK(held(ann).wear == 0);
}

TEST_CASE("a scythe mows what's ripe or wild about where it cuts, and leaves what's still growing")
{
	TestWorld world = TestWorld::boot({ .world = worlds::Flat{} });
	engine::World &w = world.world();
	world.load(O - v3s16(16, 16, 16), O + v3s16(16, 16, 16));
	PlayerSAO &ann = world.join("ann", v3f(0, 10, 0));
	const crops::Crops &crops = w.terra->field->crops();
	const auto sown = std::find_if(crops.plants().begin(), crops.plants().end(), [](const crops::Plant &p) { return !p.seed.empty() && p.stages.size() > 1; });
	REQUIRE(sown != crops.plants().end());
	const u8 plant = *crops.byId(sown->id);
	const v3s16 ground(0, 9, 0);
	const auto grow = [&](v3s16 p, u32 when) {
		world.set(p, "core:dirt");
		plot::Plot plot;
		plot.tilled = 0xffff;
		plot::eachIn(0, plot::cellsOf(sown->width), [&](int k) { plot.spots[k] = { plant, when }; });
		w.env->getMap().setPlot(p, plot);
	};
	const v3s16 beside = ground + v3s16(2, 0, 0), young = ground + v3s16(0, 0, 1), far = ground + v3s16(4, 0, 0);
	grow(ground, plot::WILD);
	grow(beside, plot::WILD);
	grow(far, plot::WILD);
	grow(young, crops::Crops::now(*w.env));
	hold(w, ann, tool(w, "scythe", "steel"));
	(void)w.terra->field->ask(w, ann, { .p = ground, .spot = 0, .verb = field::Field::Verb::Break });
	CHECK(plantsOn(w, ground) == 0);
	CHECK(plantsOn(w, beside) == 0);
	CHECK(plantsOn(w, young) > 0);
	CHECK(plantsOn(w, far) > 0);
	CHECK(held(ann).wear > 0);
	// a hand takes the one it's at
	grow(ground, plot::WILD);
	grow(beside, plot::WILD);
	hold(w, ann, "");
	(void)w.terra->field->ask(w, ann, { .p = ground, .spot = 0, .verb = field::Field::Verb::Break });
	CHECK(plantsOn(w, ground) == 0);
	CHECK(plantsOn(w, beside) > 0);
}

namespace {

std::string tool(engine::World &w, const std::string &form, const std::string &material)
{
	const std::string name = "test:" + material + "_" + form;
	if (!w.items->isKnown(name)) {
		Json::Value def;
		def["description"] = material + " " + form;
		w.items->registerItem(defs::item(name, w.terra->forms->made(form, material, def)));
	}
	return name;
}

void hold(engine::World &w, PlayerSAO &who, const std::string &item, u16 wear)
{
	who.setWieldedItem(item.empty() ? ItemStack() : ItemStack(item, 1, wear, w.items.get()));
}

ItemStack held(PlayerSAO &who)
{
	ItemStack selected;
	who.getWieldedItem(&selected);
	return selected;
}

DigParams digging(engine::World &w, const std::string &tool, const std::string &block)
{
	return getDigParams(w.nodes->get(block).groups, &ItemStack(tool, 1, 0, w.items.get()).getToolCapabilities(w.items.get()));
}

bool toldOf(const TestWorld &world, const std::string &what)
{
	const std::vector<std::string> told = world.told();
	return std::any_of(told.begin(), told.end(), [&](const std::string &line) { return line.find(what) != std::string::npos; });
}

int plantsOn(engine::World &w, v3s16 p)
{
	const MapBlock *block = w.env->getMap().getBlockNoCreateNoEx(getNodeBlockPos(p));
	const plot::Plot *plot = block ? block->m_plots.get(p - getNodeBlockPos(p) * MAP_BLOCKSIZE) : nullptr;
	return plot ? (int)std::count_if(plot->spots.begin(), plot->spots.end(), [](const plot::Spot &s) { return !s.empty(); }) : 0;
}

} // namespace
