// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Digging, placing and what falls, on the engine's world alone (was tests/checks/interact.sh and its probe): a
// block dug lies there as itself, a drop that's another block, the quarter grid's seeds,
// placing, a flower coming off with its ground, sand falling and landing, drops merging and lying still.
// (A torch and a shrub, the official mods', are a TestGame's: official.cpp.)
#include "tests/game/check.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/game/field/field.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/game/kinds/dropped.h"
#include "src/engine/runtime/game/kinds/kinds.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/game/pointing/pointedthing.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/platform/base/serialization.h"
#include "library/universe/form/shape/shape.h"
#include <algorithm>
#include <sstream>

using game_test::TestWorld;
namespace worlds = game_test::worlds;

namespace {

const v3s16 O(0, 1, 0); // the yard's middle, on its stone floor

TestWorld yard();
std::vector<std::string> itemsNear(TestWorld &world, v3s16 p, float radius);
EntitySAO *itemAt(TestWorld &world, v3s16 p);
std::vector<std::string> names(const std::optional<std::vector<ItemStack>> &stacks);
bool has(const std::vector<std::string> &all, const std::string &name);

} // namespace

TEST_CASE("a dug block lies where it was as itself, or as what it drops")
{
	TestWorld world = yard();
	engine::World &w = world.world();
	const v3s16 dug = O + v3s16(-4, 0, 0);
	world.set(dug, "core:granite", 7);
	REQUIRE(interact::dig(w, nullptr, dug));
	CHECK(world.node(dug) == "air");
	const auto lying = itemsNear(world, dug, 1.5f);
	REQUIRE(lying.size() == 1);
	CHECK(lying[0].rfind("core:granite", 0) == 0);
	CHECK(lying[0].find("palette_index") != std::string::npos); // and keeps its colour

	const v3s16 grass = O + v3s16(-4, 0, 3);
	world.set(grass, "core:grass");
	interact::dig(w, nullptr, grass);
	CHECK(itemsNear(world, grass, 1.5f) == std::vector<std::string>{ "core:dirt" });

	const v3s16 seam = O + v3s16(4, 0, 4);
	world.set(seam, "core:seam");
	CHECK_FALSE(interact::dig(w, nullptr, seam));
	CHECK(world.node(seam) == "core:seam");
}

TEST_CASE("a seed sown in tilled earth gives itself back green and its crop ripe, and its plot is saved")
{
	TestWorld world = yard();
	engine::World &w = world.world();
	field::Field &field = *w.terra->field;
	const v3s16 earth = O + v3s16(-2, -1, 4), rock = O + v3s16(-3, -1, 4);
	world.set(earth, "core:dirt");
	const auto plotAt = [&w](v3s16 p) {
		const MapBlock *b = w.env->getMap().getBlockNoCreateNoEx(getNodeBlockPos(p));
		return b ? b->m_plots.get(p - getNodeBlockPos(p) * MAP_BLOCKSIZE) : nullptr;
	};
	const auto refusal = [&](v3s16 p, int spot, const std::string &seed) {
		try {
			field.sow(w, p, spot, 1, seed, plot::SPOTS);
		} catch (const field::Field::Refused &e) {
			return std::string(e.what());
		}
		return std::string();
	};
	CHECK_FALSE(refusal(earth, 5, "core:wheat_seeds").empty()); // a seed takes only in tilled ground
	field.till(w, earth, 5, 2); // (a half block's: spots 0, 1, 4 and 5)
	REQUIRE(plotAt(earth));
	CHECK(plotAt(earth)->isTilled(0));
	CHECK(plotAt(earth)->isTilled(5));
	CHECK_FALSE(plotAt(earth)->isTilled(2));
	CHECK(refusal(earth, 5, "core:wheat_seeds").empty());
	const plot::Plot *sown = plotAt(earth);
	const std::optional<u8> wheat = field.crops().sownBy("core:wheat_seeds");
	REQUIRE(sown);
	REQUIRE(wheat);
	CHECK(sown->spots[5].plant == *wheat);
	CHECK_FALSE(field.crops().ripe(sown->spots[5], crops::Crops::now(*w.env))); // green
	CHECK_FALSE(refusal(earth, 5, "core:wheat_seeds").empty()); // a spot holds one plant
	CHECK_FALSE(refusal(rock, 0, "core:wheat_seeds").empty()); // stone takes no seed
	CHECK_FALSE(refusal(earth, 6, "core:stick").empty()); // a stick isn't a seed

	const auto green = names(field.broken(w, earth, 5));
	CHECK(has(green, "core:wheat_seeds"));
	CHECK_FALSE(has(green, "core:wheat"));
	REQUIRE(plotAt(earth)); // the spot's empty, its ground still tilled
	CHECK(plotAt(earth)->spots[5].empty());
	CHECK(plotAt(earth)->isTilled(5));
	CHECK_FALSE(field.broken(w, earth, 5));
	// the whole block tilled and sown: a plant to each spot (a quarter's crop), as many as there are seeds
	field.till(w, earth, 0, 4);
	CHECK(field.sow(w, earth, 0, 4, "core:wheat_seeds", plot::SPOTS) == plot::SPOTS);
	field.till(w, earth, 0, 4); // (tilled again: what grew there broken)
	CHECK(field.sow(w, earth, 7, 4, "core:wheat_seeds", 3) == 3);

	plot::Plot ripe;
	ripe.spots[9] = { *wheat, plot::WILD };
	w.env->getMap().setPlot(earth, ripe);
	CHECK(has(names(field.broken(w, earth, 9)), "core:wheat"));

	ripe.spots[3] = { *wheat, 1234 };
	ripe.tilled = 0x0f0f; // (kept with it)
	w.env->getMap().setPlot(earth, ripe);
	MapBlock *block = w.env->getMap().getBlockNoCreateNoEx(getNodeBlockPos(earth));
	std::ostringstream os(std::ios::binary);
	block->serialize(os, SER_FMT_VER_HIGHEST_WRITE, true, -1);
	MapBlock loaded(block->getPos(), &w.defs);
	std::istringstream is(os.str(), std::ios::binary);
	loaded.deSerialize(is, SER_FMT_VER_HIGHEST_READ, true);
	const plot::Plot *back = loaded.m_plots.get(earth - getNodeBlockPos(earth) * MAP_BLOCKSIZE);
	REQUIRE(back);
	CHECK(*back == ripe);
}

// Breaking by size (Tab, 2026-12-24: field/clearing.h): the half or whole block round the spot aimed at, every
// plant in it gone, one over several spots whole.
TEST_CASE("plants broken by size: a half block clears its four spots, a whole block all sixteen, each plant once")
{
	TestWorld world = yard();
	engine::World &w = world.world();
	field::Field &field = *w.terra->field;
	const v3s16 earth = O + v3s16(2, -1, -4);
	world.set(earth, "core:dirt");
	const std::optional<u8> wheat = field.crops().sownBy("core:wheat_seeds");
	REQUIRE(wheat);
	plot::Plot meadow;
	for (int i = 0; i < plot::SPOTS; i++)
		meadow.spots[i] = { *wheat, plot::WILD };
	w.env->getMap().setPlot(earth, meadow);
	const auto plotAt = [&w](v3s16 p) {
		const MapBlock *b = w.env->getMap().getBlockNoCreateNoEx(getNodeBlockPos(p));
		return b ? b->m_plots.get(p - getNodeBlockPos(p) * MAP_BLOCKSIZE) : nullptr;
	};
	const auto standing = [&]() {
		int n = 0;
		for (const plot::Spot &s : plotAt(earth)->spots)
			n += !s.empty();
		return n;
	};

	const auto half = field.broken(w, earth, 5, 2); // spots 0, 1, 4 and 5
	REQUIRE(half);
	CHECK(has(names(half), "core:wheat")); // (ripe: what each gives, by its chances)
	CHECK(standing() == plot::SPOTS - 4);
	CHECK(plotAt(earth)->spots[0].empty());
	CHECK_FALSE(plotAt(earth)->spots[2].empty());
	CHECK_FALSE(field.broken(w, earth, 0, 2)); // nothing left there
	CHECK(field.broken(w, earth, 10, 4));
	CHECK((plotAt(earth) == nullptr || standing() == 0)); // the whole block's, the twelve left
}

TEST_CASE("a block placed goes above what's pointed at, and one goes from the stack")
{
	TestWorld world = yard();
	ItemStack stack("core:log", 5, 0, world.world().defs.idef());
	PointedThing at;
	at.type = POINTEDTHING_NODE;
	at.node_undersurface = O + v3s16(2, -1, 0);
	at.node_abovesurface = O + v3s16(2, 0, 0);
	REQUIRE(interact::place(world.world(), nullptr, stack, at));
	CHECK(world.node(O + v3s16(2, 0, 0)) == "core:log");
	CHECK(stack.count == 4);
}

TEST_CASE("a poppy comes off when its ground's dug, and lies there")
{
	TestWorld world = yard();
	const v3s16 ground = O + v3s16(0, 0, -3), flower = ground + v3s16(0, 1, 0);
	world.set(ground, "core:dirt");
	world.set(flower, "core:poppy");
	interact::dig(world.world(), nullptr, ground);
	CHECK(world.node(flower) == "air");
	CHECK(has(itemsNear(world, flower, 2), "core:poppy"));
}

TEST_CASE("sand over a hole falls, and lands on the floor as sand")
{
	TestWorld world = yard();
	const v3s16 sand = O + v3s16(4, 4, -2);
	world.set(sand, "core:sand");
	interact::settle(*world.world().env, sand);
	CHECK(world.node(sand) == "air");
	world.run(3);
	CHECK(world.node(O + v3s16(4, 0, -2)) == "core:sand");
}

TEST_CASE("drops lying together become one stack")
{
	TestWorld world = yard();
	const v3s16 heap = O + v3s16(-2, 0, -4);
	for (int i = 0; i < 3; i++)
		spawnItem(*world.world().env, intToFloat(heap, 1), ItemStack("core:dirt", 2, 0, world.world().defs.idef()));
	world.run(3);
	CHECK(itemsNear(world, heap, 1) == std::vector<std::string>{ "core:dirt 6" });
}

// F held (dropped::gather): what lies within reach of the feet is taken, each as F on it would; further off stays.
TEST_CASE("F held picks up everything lying round your feet, and nothing out of reach")
{
	TestWorld world = yard();
	engine::World &w = world.world();
	const auto drop = [&](v3s16 p, const char *item) { spawnItem(*w.env, intToFloat(p, 1), ItemStack(item, 3, 0, w.defs.idef())); };
	drop(O + v3s16(1, 0, 0), "core:dirt");
	drop(O + v3s16(-1, 0, 1), "core:sand");
	drop(O + v3s16(0, 1, -1), "core:grass");
	drop(O + v3s16(5, 0, 0), "core:granite"); // out of reach
	world.run(2); // landed
	PlayerSAO &alice = world.join("alice", intToFloat(O, 1) - v3f(0, 0.5f, 0));
	CHECK(dropped::gather(*w.env, alice) == 3);
	world.run(0.2f);
	const InventoryList *main = alice.getInventory()->getList("main");
	REQUIRE(main);
	const auto carried = [&](const std::string &item) {
		int n = 0;
		for (u32 i = 0; i < main->getSize(); i++)
			n += main->getItem(i).name == item ? main->getItem(i).count : 0;
		return n;
	};
	CHECK(carried("core:dirt") == 3);
	CHECK(carried("core:sand") == 3);
	CHECK(carried("core:grass") == 3);
	CHECK(carried("core:granite") == 0);
	CHECK(itemsNear(world, O, dropped::GATHER).empty());
	CHECK(itemsNear(world, O + v3s16(5, 0, 0), 1).size() == 1);
}

// (It once rose out of the cell it lay in, "stuck", fell back, and rose again: a bob.)
TEST_CASE("a drop lies still where it lands, on whole stone and on sand cut to half a node")
{
	TestWorld world = yard();
	engine::World &w = world.world();
	const v3s16 cut = O + v3s16(2, 0, 4), whole = O + v3s16(-2, 0, 4);
	shape::Shape half;
	for (int i = 0; i < 16; i++)
		for (int k = 0; k < 16; k++)
			for (int j = 0; j < 8; j++)
				half.set(v3s16(i, j, k), true);
	// (a patch, so there's no free side beside it: pushed out, it went up)
	for (s16 x = -1; x <= 1; x++)
		for (s16 z = -1; z <= 1; z++) {
			world.set(cut + v3s16(x, 0, z), "core:sand");
			w.env->getMap().setShape(cut + v3s16(x, 0, z), half);
		}
	spawnItem(*w.env, intToFloat(cut, 1) + v3f(0, 0.5f, 0), ItemStack("core:dirt", 1, 0, w.defs.idef()));
	spawnItem(*w.env, intToFloat(whole, 1) + v3f(0, 0.5f, 0), ItemStack("core:dirt", 1, 0, w.defs.idef()));
	world.run(2); // landed
	struct Span { float low = 1e9f, high = -1e9f; };
	Span onSand, onStone;
	for (int i = 0; i < 30; i++) {
		world.run(0.1f);
		for (auto [p, span] : { std::pair{ cut, &onSand }, std::pair{ whole, &onStone } })
			if (EntitySAO *e = itemAt(world, p)) {
				span->low = std::min(span->low, e->getBasePosition().Y / BS);
				span->high = std::max(span->high, e->getBasePosition().Y / BS);
			}
	}
	REQUIRE(itemAt(world, whole) != nullptr); // (an empty span reads as still)
	REQUIRE(itemAt(world, cut) != nullptr);
	CHECK(onStone.high - onStone.low < 0.02f);
	CHECK(onSand.high - onSand.low < 0.02f);
}

namespace {

// A stone floor with room over it, kept active: what falls and what's dropped stays.
TestWorld yard()
{
	TestWorld world = TestWorld::boot({ .world = worlds::Flat{} });
	world.load(O - v3s16(8, 4, 8), O + v3s16(8, 12, 8));
	world.keep(O - v3s16(8, 4, 8), O + v3s16(8, 12, 8));
	return world;
}

// The dropped items lying round p: their items, as their entities hold them.
std::vector<std::string> itemsNear(TestWorld &world, v3s16 p, float radius)
{
	std::vector<ServerActiveObject *> near;
	world.world().env->getObjectsInsideRadius(near, intToFloat(p, BS), radius * BS, [](ServerActiveObject *o) {
		return !o->isGone() && o->getType() == ACTIVEOBJECT_TYPE_LUAENTITY &&
				static_cast<EntitySAO *>(o)->getName() == "__builtin:item";
	});
	std::vector<std::string> out;
	for (ServerActiveObject *o : near)
		out.push_back(static_cast<EntitySAO *>(o)->properties().wield_item);
	return out;
}

// The dropped item nearest p, within a node: null if there's none.
EntitySAO *itemAt(TestWorld &world, v3s16 p)
{
	std::vector<ServerActiveObject *> near;
	world.world().env->getObjectsInsideRadius(near, intToFloat(p, BS), 1.5f * BS, [](ServerActiveObject *o) {
		return !o->isGone() && o->getType() == ACTIVEOBJECT_TYPE_LUAENTITY &&
				static_cast<EntitySAO *>(o)->getName() == "__builtin:item";
	});
	return near.empty() ? nullptr : static_cast<EntitySAO *>(near.front());
}

std::vector<std::string> names(const std::optional<std::vector<ItemStack>> &stacks)
{
	std::vector<std::string> out;
	for (const ItemStack &i : stacks ? *stacks : std::vector<ItemStack>())
		out.push_back(i.name);
	return out;
}

bool has(const std::vector<std::string> &all, const std::string &name)
{
	return std::find(all.begin(), all.end(), name) != all.end();
}

} // namespace
