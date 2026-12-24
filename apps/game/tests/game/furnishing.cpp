// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Furnishing (sprint 201), as a TestGame's official mods declare it: a trapdoor flipping up and lying high, a gate
// opening away from whoever opens it, a chest's slots, falling out of it when it's broken; big pieces placed, dug and
// used whole, and what mounts on a wall or under a ceiling.
#include "tests/game/check.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/content/nodemetadata.h"
#include "src/engine/build/define/content/sunk.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/game/interact/doors.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/game/interact/pieces.h"
#include "src/engine/runtime/game/interact/connects.h"
#include "src/engine/runtime/game/beds/beds.h"
#include "src/engine/runtime/game/pointing/pointedthing.h"
#include "src/engine/runtime/game/stations/stations.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"

using game_test::Mods;
using game_test::TestGame;
namespace worlds = game_test::worlds;
namespace doors = interact::doors;
namespace pieces = interact::pieces;

namespace {
constexpr v3s16 AT{ 0, 2, 0 };
// Someone's eye `off` nodes from AT.
v3f eyeAt(v3f off) { return (intToFloat(AT, 1.f) + off) * BS; }
} // namespace

TEST_CASE("a trapdoor: used, it flips up and back, keeping its facing; put high, it's its high twin")
{
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official });
	engine::World &w = game.world();
	game.load({ -2, 0, -2 }, { 2, 4, 2 });
	const NodeDefManager &ndef = *w.nodes;
	const ContentFeatures &f = ndef.get("furniture:oak_trapdoor");
	CHECK(f.rightclickable);
	CHECK(f.toggles == "furniture:oak_trapdoor__open");
	CHECK(f.high == "furniture:oak_trapdoor__high");
	CHECK(ndef.get("furniture:oak_trapdoor__open").groups.count("not_in_creative_inventory") == 1);

	game.set(AT, "furniture:oak_trapdoor", 1);
	CHECK(doors::use(*w.env, ndef, AT, eyeAt({ 0, 1, 3 })));
	CHECK(game.node(AT) == "furniture:oak_trapdoor__open");
	CHECK((w.env->getMap().getNode(AT).param2 & 0x03) == 1);
	CHECK(doors::use(*w.env, ndef, AT, eyeAt({ 0, 1, 3 })));
	CHECK(game.node(AT) == "furniture:oak_trapdoor");

	// put high, it lies at the top of its block; opened, it's the same open trapdoor, and closed, a low one
	MapNode n(ndef.getId("furniture:oak_trapdoor"), 0, 2);
	const doors::Placing high = doors::placing(ndef, n, AT, { .eye = eyeAt({ 0, 1, 3 }), .look = { 0, 0, -1 }, .high = true });
	CHECK(ndef.get(high.lower).name == "furniture:oak_trapdoor__high");
	CHECK(ndef.get("furniture:oak_trapdoor__high").toggles == "furniture:oak_trapdoor__open");
	const doors::Placing low = doors::placing(ndef, n, AT, { .eye = eyeAt({ 0, 1, 3 }), .look = { 0, 0, -1 } });
	CHECK(ndef.get(low.lower).name == "furniture:oak_trapdoor");

	// dug in any form, it gives the trapdoor
	const ContentFeatures &open = ndef.get("furniture:oak_trapdoor__open");
	CHECK(open.drop == "furniture:oak_trapdoor");
}

TEST_CASE("a gate opens away from whoever opens it, and stays in its line opened from the side")
{
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official });
	engine::World &w = game.world();
	game.load({ -2, 0, -2 }, { 2, 4, 2 });
	const NodeDefManager &ndef = *w.nodes;
	CHECK(ndef.get("furniture:oak_gate").away);
	const auto facing = [&] { return w.env->getMap().getNode(AT).param2 & 0x03; };

	// faced 0, its front toward −z, as placed by someone there; opened from +z it turns end for end (2), so it swings
	// away from them; closed and opened from −z, it's back as it was
	game.set(AT, "furniture:oak_gate", 0);
	CHECK(doors::use(*w.env, ndef, AT, eyeAt({ 0, 1, 3 })));
	CHECK(game.node(AT) == "furniture:oak_gate__open");
	CHECK(facing() == 2);
	CHECK(doors::use(*w.env, ndef, AT, eyeAt({ 0, 1, 3 })));
	CHECK(game.node(AT) == "furniture:oak_gate");
	CHECK(doors::use(*w.env, ndef, AT, eyeAt({ 0, 1, -3 })));
	CHECK(facing() == 0);
	CHECK(doors::use(*w.env, ndef, AT, eyeAt({ 0, 1, -3 })));

	// opened from the side (+x), it keeps its line
	CHECK(doors::use(*w.env, ndef, AT, eyeAt({ 3, 1, 0 })));
	CHECK((facing() == 0 || facing() == 2));
}

TEST_CASE("a chest keeps 27 slots, used with F, and broken, what's in them falls out")
{
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official });
	engine::World &w = game.world();
	game.load({ -2, 0, -2 }, { 2, 4, 2 });
	const ContentFeatures &f = w.nodes->get("furniture:oak_chest");
	CHECK(f.storage == 27);
	CHECK(f.rightclickable);
	CHECK(f.drawtype == NDT_MESH);
	CHECK(f.param_type_2 == CPT2_4DIR);

	// a chest as the engine keeps one: its node's list `store`, with things in it
	game.set(AT, "furniture:oak_chest");
	Map &map = w.env->getMap();
	NodeMetadata *meta = new NodeMetadata(w.items.get());
	REQUIRE(map.setNodeMetadata(AT, meta));
	InventoryList *store = meta->getInventory()->addList("store", 27);
	store->changeItem(3, ItemStack("materials:oak_planks", 12, 0, w.items.get()));
	store->changeItem(20, ItemStack("core:log", 2, 0, w.items.get()));
	const std::vector<ItemStack> out = stations::Stations::emptied(map, AT);
	REQUIRE(out.size() == 2);
	CHECK(out[0].getItemString(false) == "materials:oak_planks 12");
	CHECK(out[1].getItemString(false) == "core:log 2");
	CHECK(stations::Stations::emptied(map, AT).empty());   // taken out once

	// nothing's theirs to move in it but the one they have open
	const stations::Stations none;
	CHECK_FALSE(none.reaches("alice", AT));
}

TEST_CASE("a big piece: placed whole where there's room, turned with its facing, dug whole from any of its blocks")
{
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official });
	engine::World &w = game.world();
	game.load({ -3, 0, -3 }, { 3, 5, 3 });
	const NodeDefManager &ndef = *w.nodes;
	Map &map = w.env->getMap();

	// a wardrobe two tall: its top above it, a part of it
	const MapNode wardrobe(ndef.getId("furniture:oak_wardrobe"), 0, 0);
	const pieces::Put put = pieces::put(ndef, map, wardrobe, { .under = AT - v3s16(0, 1, 0), .above = AT, .at = AT });
	REQUIRE_FALSE(put.refused);
	REQUIRE(put.rest.size() == 1);
	CHECK(put.rest[0].first == AT + v3s16(0, 1, 0));
	CHECK(ndef.get(put.rest[0].second).name == "furniture:oak_wardrobe__0_1_0");
	CHECK(ndef.get("furniture:oak_wardrobe__0_1_0").storage == 0);   // used, a piece is its first block's
	CHECK(ndef.get("furniture:oak_wardrobe__0_1_0").rightclickable);

	// a long table, faced 1 (+x): its second block turned from +x to −z
	const MapNode table(ndef.getId("furniture:oak_long_table"), 0, 1);
	const pieces::Put turned = pieces::put(ndef, map, table, { .under = AT - v3s16(0, 1, 0), .above = AT, .at = AT });
	REQUIRE(turned.rest.size() == 1);
	CHECK(turned.rest[0].first == AT + v3s16(0, 0, -1));

	// where its top would go is taken: refused, nothing placed
	game.set(AT + v3s16(0, 1, 0), "core:stone");
	CHECK(pieces::put(ndef, map, wardrobe, { .under = AT - v3s16(0, 1, 0), .above = AT, .at = AT }).refused);
	game.set(AT + v3s16(0, 1, 0), "air");

	// placed by the engine on a floor, then dug from its top: both blocks gone, one wardrobe given
	game.set(AT - v3s16(0, 1, 0), "core:stone");
	game.set(AT, "air");
	ItemStack stack("furniture:oak_wardrobe", 1, 0, w.items.get());
	const PointedThing on(AT - v3s16(0, 1, 0), AT, AT - v3s16(0, 1, 0), v3f(AT.X, AT.Y - 0.5f, AT.Z) * BS, v3f(0, 1, 0), 0, 0, PointabilityType::POINTABLE);
	REQUIRE(interact::place(w, nullptr, stack, on));
	CHECK(game.node(AT) == "furniture:oak_wardrobe");
	CHECK(game.node(AT + v3s16(0, 1, 0)) == "furniture:oak_wardrobe__0_1_0");
	CHECK(pieces::first(ndef, map, AT + v3s16(0, 1, 0)) == AT);
	CHECK(interact::dig(w, nullptr, AT + v3s16(0, 1, 0)));
	CHECK(game.node(AT) == "air");
	CHECK(game.node(AT + v3s16(0, 1, 0)) == "air");
	CHECK(ndef.get("furniture:oak_wardrobe__0_1_0").drop == "furniture:oak_wardrobe");
}

TEST_CASE("furniture sits on ground cut lower than its block's floor, sunk to it by quarters, its boxes with it")
{
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official });
	engine::World &w = game.world();
	game.load({ -3, 0, -3 }, { 3, 5, 3 });
	const NodeDefManager &ndef = *w.nodes;
	Map &map = w.env->getMap();
	const auto cut = [&](int rows) {
		game.set(AT - v3s16(0, 1, 0), "core:stone");
		shape::Shape s;
		for (s32 y = 0; y < rows; y++)
			for (s32 z = 0; z < shape::STEPS; z++)
				s.setRow(y, z, 0xffff);
		map.setShape(AT - v3s16(0, 1, 0), s);
	};
	const MapNode stool(ndef.getId("furniture:oak_stool"), 0, 1);
	const auto put = [&]() { return pieces::put(ndef, map, stool, { .under = AT - v3s16(0, 1, 0), .above = AT, .at = AT }).n; };

	// the ground under it cut half down: it sinks half a block, its facing kept, its boxes lowered with it
	cut(8);
	const MapNode half = put();
	CHECK(sunk::depth(ndef.get(half), half.param2) == 8);
	CHECK((half.param2 & 0x03) == 1);
	std::vector<aabb3f> boxes;
	half.getCollisionBoxes(&ndef, &boxes);
	REQUIRE_FALSE(boxes.empty());
	f32 low = 1e9f;
	for (const aabb3f &b : boxes)
		low = std::min(low, b.MinEdge.Y);
	CHECK(low == doctest::Approx(-BS)); // its feet on the cut, half a block under its own floor
	// cut a quarter down, a quarter; whole, not at all
	cut(12);
	CHECK(sunk::depth(ndef.get(put()), put().param2) == 4);
	map.setShape(AT - v3s16(0, 1, 0), shape::Shape::whole()); // (whole: no shape)
	CHECK(sunk::depth(ndef.get(put()), put().param2) == 0);
	// a door's open bit and the sink are each their own
	CHECK((sunk::with(doors::DOOR_OPEN | 3, 12) & (doors::DOOR_OPEN | 3)) == (doors::DOOR_OPEN | 3));
}

TEST_CASE("a wall shelf goes only against a wall, its back to it; a lantern only under a ceiling")
{
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official });
	engine::World &w = game.world();
	game.load({ -3, 0, -3 }, { 3, 5, 3 });
	const NodeDefManager &ndef = *w.nodes;
	Map &map = w.env->getMap();
	const MapNode shelf(ndef.getId("furniture:oak_wall_shelf"), 0, 0);
	CHECK(pieces::put(ndef, map, shelf, { .under = AT - v3s16(0, 1, 0), .above = AT, .at = AT }).refused);
	// against a wall at +x: faced 1, so its back (+z as placed facing 0) turns to +x
	const pieces::Put wall = pieces::put(ndef, map, shelf, { .under = AT + v3s16(1, 0, 0), .above = AT, .at = AT });
	REQUIRE_FALSE(wall.refused);
	CHECK((wall.n.param2 & 0x03) == 1);
	const pieces::Put back = pieces::put(ndef, map, shelf, { .under = AT + v3s16(0, 0, -1), .above = AT, .at = AT });
	CHECK((back.n.param2 & 0x03) == 2);

	const MapNode lantern(ndef.getId("furniture:hanging_lantern"), 0, 0);
	CHECK(pieces::put(ndef, map, lantern, { .under = AT - v3s16(0, 1, 0), .above = AT, .at = AT }).refused);
	CHECK(pieces::put(ndef, map, lantern, { .under = AT + v3s16(1, 0, 0), .above = AT, .at = AT }).refused);
	CHECK_FALSE(pieces::put(ndef, map, lantern, { .under = AT + v3s16(0, 1, 0), .above = AT, .at = AT }).refused);
	CHECK(ndef.get(lantern).light_source > 0);
}

TEST_CASE("a fence joins the fence beside it, a gate, and a solid block, and lets go when they're gone")
{
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official });
	engine::World &w = game.world();
	game.load({ -3, 0, -3 }, { 3, 5, 3 });
	ServerEnvironment &env = *w.env;
	CHECK(w.nodes->get("furniture:oak_fence").ways.size() == 16);
	CHECK(w.nodes->get("furniture:oak_gate").connects == "fence");

	// placed facing 1, it's drawn in the world's frame all the same: alone, its post
	game.set(AT, "furniture:oak_fence", 1);
	interact::connects::around(env, AT);
	CHECK(game.node(AT) == "furniture:oak_fence");
	CHECK((env.getMap().getNode(AT).param2 & 0x03) == 0);

	// a fence at +z (bit 0) and a gate at +x (bit 1): both joined; their own way too, toward it
	game.set(AT + v3s16(0, 0, 1), "furniture:spruce_fence");
	interact::connects::around(env, AT + v3s16(0, 0, 1));
	game.set(AT + v3s16(1, 0, 0), "furniture:oak_gate");
	interact::connects::around(env, AT + v3s16(1, 0, 0));
	CHECK(game.node(AT) == "furniture:oak_fence__c3");
	CHECK(game.node(AT + v3s16(0, 0, 1)) == "furniture:spruce_fence__c4");  // toward −z
	// a solid block at −x (bit 3)
	game.set(AT + v3s16(-1, 0, 0), "core:stone");
	interact::connects::around(env, AT + v3s16(-1, 0, 0));
	CHECK(game.node(AT) == "furniture:oak_fence__c11");
	// the gate gone: let go
	game.set(AT + v3s16(1, 0, 0), "air");
	interact::connects::around(env, AT + v3s16(1, 0, 0));
	CHECK(game.node(AT) == "furniture:oak_fence__c9");
	// a pane doesn't join a fence
	game.set(AT + v3s16(0, 0, -1), "furniture:glass_pane");
	interact::connects::around(env, AT + v3s16(0, 0, -1));
	CHECK(game.node(AT) == "furniture:oak_fence__c9");
	CHECK(game.node(AT + v3s16(0, 0, -1)) == "furniture:glass_pane");
	CHECK(w.nodes->get("furniture:oak_fence__c9").drop == "furniture:oak_fence");
}

TEST_CASE("a chair's a seat, a ladder's climbed, and a bed's where its sleeper wakes, sleeping the night through")
{
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official });
	engine::World &w = game.world();
	game.load({ -3, 0, -3 }, { 3, 5, 3 });
	const NodeDefManager &ndef = *w.nodes;
	CHECK(itemgroup_get(ndef.get("furniture:oak_chair").groups, "seat") == 8);
	CHECK(ndef.get("furniture:oak_ladder").climbable);
	CHECK_FALSE(ndef.get("furniture:oak_ladder").walkable);
	CHECK(ndef.get("furniture:oak_bed").groups.count("bed") == 1);
	CHECK(ndef.get("furniture:oak_bed__0_0_1").groups.count("bed") == 1);   // either half's lain in

	// no one here: no one's asleep, nothing to skip; a block that isn't a bed isn't lain in
	beds::Beds beds;
	CHECK_FALSE(beds.step(w));
	game.set(AT, "furniture:oak_bed");
	game.set(AT + v3s16(1, 0, 0), "furniture:oak_chair");
	CHECK(itemgroup_get(ndef.get(game.node(AT + v3s16(1, 0, 0))).groups, "bed") == 0);
}
