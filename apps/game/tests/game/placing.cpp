// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Blocks placed by parts (sprint 192, engine/runtime/game/cut/blocks.h): a half-metre cube of a block goes across
// the metre grid; into cut ground it stands flush, the ground given back; dug at any block it's in, it comes back
// whole, once.
#include "tests/game/check.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"

using game_test::TestWorld;
namespace worlds = game_test::worlds;

namespace {
int carried(PlayerSAO &who, const std::string &item);
}

TEST_CASE("a block placed by halves: across the grid, flush on cut ground, its ground given back, dug back whole")
{
	TestWorld world = TestWorld::boot({ .world = worlds::Flat{ .ground = "core:stone", .top = -1 } });
	world.load({ -2, -2, -2 }, { 3, 3, 3 });
	engine::World &w = world.world();
	Map &map = w.env->getMap();
	// the ground cut half down where it's built on: dirt, its lower half
	world.set({ 0, 0, 0 }, "core:dirt");
	shape::Shape half;
	for (s32 y = 0; y < shape::STEPS / 2; y++)
		for (s32 z = 0; z < shape::STEPS; z++)
			half.setRow(y, z, 0xffff);
	map.setShape({ 0, 0, 0 }, half);

	PlayerSAO &alice = world.join("alice", { 1, 1, -2 });
	alice.setWieldedItem(ItemStack("core:stone", 3, 0, w.defs.idef()));
	Json::Value place;
	place["at"] = Json::arrayValue; // a half-metre cube over four columns, its corner on the cut dirt
	for (int c : { 12, 8, 12 })
		place["at"].append(c);
	place["part"] = 8;
	place["axes"] = Json::arrayValue;
	for (int a : { 0, 2, 1 })
		place["axes"].append(a);
	w.terra->cuts->place(w, &alice, place);

	for (const v3s16 p : { v3s16(0, 0, 0), v3s16(1, 0, 0), v3s16(0, 0, 1), v3s16(1, 0, 1) })
		CHECK(world.node(p) == "core:stone");
	CHECK(map.getShape({ 1, 0, 1 })->count() == 4 * 8 * 4);   // its far corner: a quarter of it each way across
	CHECK(map.getShape({ 0, 0, 0 })->count() == 2048 + 128);  // the cut dirt became its footing, flush
	CHECK(carried(alice, "core:dirt") == 1);                   // and the dirt came back
	ItemStack sel, hand;
	CHECK(alice.getWieldedItem(&sel, &hand).count == 2);

	// dug at its far corner, it comes back whole, out of every block it was in
	CHECK(w.terra->cuts->dig(w, &alice, { 1, 0, 1 }));
	CHECK(world.node({ 1, 0, 1 }) == "air");
	CHECK(world.node({ 1, 0, 0 }) == "air");
	CHECK(map.getShape({ 0, 0, 0 })->count() == 2048);        // the footing stays
	CHECK(carried(alice, "core:stone") == 3);
	CHECK_FALSE(w.terra->cuts->dig(w, &alice, { 1, 0, 0 })); // nothing more to give
}

namespace {
int carried(PlayerSAO &who, const std::string &item)
{
	int n = 0;
	const InventoryList *main = who.getInventory()->getList("main");
	for (u32 i = 0; main && i < main->getSize(); i++)
		if (main->getItem(i).name == item)
			n += main->getItem(i).count;
	return n;
}
} // namespace
