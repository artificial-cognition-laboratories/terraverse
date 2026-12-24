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
#include "src/engine/build/define/content/nodemetadata.h"
#include "src/engine/runtime/game/cut/blocks.h"
#include "library/universe/form/cut/cut.h"

using game_test::TestWorld;
namespace worlds = game_test::worlds;

namespace {
int carried(PlayerSAO &who, const std::string &item);
// The sixteenths filled in the block at p: its shape's, or all of them for a whole block (it keeps none).
u32 filled(Map &map, v3s16 p);
// A place's payload: its lowest corner (world sixteenths), its part, axes along, across, in.
Json::Value placing(v3s32 at, int part);
// What a client shows at once for a place of `block` in `box` (client/world/cut/placing.cpp, Cutting::predict): each
// block it goes into and what it becomes, by the same rules the server places by; none where it's refused.
std::optional<std::vector<std::pair<v3s16, shape::Shape>>> predicted(engine::World &w, content_t block, const peel::Box &box);
// The edits a refusal sends (Cuts::resend), counted.
class Resent : public MapEventReceiver
{
public:
	explicit Resent(Map &map) : m_map(map) { m_map.addEventReceiver(this); }
	~Resent() { m_map.removeEventReceiver(this); }
	Resent(const Resent &) = delete;
	Resent &operator=(const Resent &) = delete;
	void onMapEditEvent(const MapEditEvent &event) override { swaps += event.type == MEET_SWAPNODE; }
	int swaps = 0;

private:
	Map &m_map;
};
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

TEST_CASE("a metre off the grid (sprint 202): carved out of the two blocks it's in, and a block placed back on its rows")
{
	TestWorld world = TestWorld::boot({ .world = worlds::Flat{ .ground = "core:stone", .top = -1 } });
	world.load({ -2, -2, -2 }, { 3, 3, 3 });
	engine::World &w = world.world();
	Map &map = w.env->getMap();
	// ground half a metre over the grid: dirt whole at y 0, its lower half at y 1
	world.set({ 0, 0, 0 }, "core:dirt");
	world.set({ 0, 1, 0 }, "core:dirt");
	shape::Shape half;
	for (s32 y = 0; y < shape::STEPS / 2; y++)
		for (s32 z = 0; z < shape::STEPS; z++)
			half.setRow(y, z, 0xffff);
	map.setShape({ 0, 1, 0 }, half);
	PlayerSAO &alice = world.join("alice", { 1, 2, -2 });
	alice.setWieldedItem(ItemStack("core:stone", 2, 0, w.defs.idef())); // (held first: what's dug goes beside it)

	const auto box = [](int y, int size) {
		Json::Value b;
		b["at"] = Json::arrayValue;
		for (int c : { 0, y, 0 })
			b["at"].append(c);
		b["size"] = size;
		return b;
	};
	// a metre from where they stand (half a metre up): its rows start there, so the half over the grid goes, and the
	// upper half of the block under it
	w.terra->cuts->carve(w, &alice, box(8, 16));
	CHECK(world.node({ 0, 1, 0 }) == "air");
	CHECK(filled(map, { 0, 0, 0 }) == shape::CELLS / 2);
	CHECK(carried(alice, "core:dirt") == 1); // (the block wholly carved, its drops; the other's half stays)
	// off a quarter, refused: nothing changes
	w.terra->cuts->carve(w, &alice, box(2, 16));
	CHECK(filled(map, { 0, 0, 0 }) == shape::CELLS / 2);

	// a whole metre placed on the same rows: on the cut dirt flush, the dirt given back, half in the block over it
	Json::Value place;
	place["at"] = Json::arrayValue;
	for (int c : { 0, 8, 0 })
		place["at"].append(c);
	place["part"] = 16;
	place["axes"] = Json::arrayValue;
	for (int a : { 0, 2, 1 })
		place["axes"].append(a);
	w.terra->cuts->place(w, &alice, place);
	CHECK(world.node({ 0, 0, 0 }) == "core:stone");
	CHECK(world.node({ 0, 1, 0 }) == "core:stone");
	CHECK(filled(map, { 0, 0, 0 }) == shape::CELLS);     // its footing, and its lower half
	CHECK(filled(map, { 0, 1, 0 }) == shape::CELLS / 2); // its upper half
	CHECK(carried(alice, "core:dirt") == 2);
	// dug, it comes back whole, and the footing stays
	CHECK(w.terra->cuts->dig(w, &alice, { 0, 1, 0 }));
	CHECK(world.node({ 0, 1, 0 }) == "air");
	CHECK(filled(map, { 0, 0, 0 }) == shape::CELLS / 2);
}

TEST_CASE("what the placing client shows at once is what the server places, and a refusal sends the blocks back (sprint 202)")
{
	TestWorld world = TestWorld::boot({ .world = worlds::Flat{ .ground = "core:stone", .top = -1 } });
	world.load({ -2, -2, -2 }, { 3, 3, 3 });
	engine::World &w = world.world();
	Map &map = w.env->getMap();
	const content_t stone = w.nodes.get()->getId("core:stone");
	// cut dirt to take, at (0, 0, 0): its lower half
	world.set({ 0, 0, 0 }, "core:dirt");
	map.setShape({ 0, 0, 0 }, shape::Shape::ofQuarters(0x00000000FFFFFFFFull));
	world.set({ 2, 0, 0 }, "core:dirt");
	PlayerSAO &alice = world.join("alice", { 1, 1, -2 });
	alice.setWieldedItem(ItemStack("core:stone", 20, 0, w.defs.idef()));

	struct Case { const char *what; v3s32 at; int part; bool placed; };
	const Case cases[] = {
		{ "a quarter on the cut dirt, taking it", { 0, 8, 0 }, 4, true },
		{ "a quarter beside it, sharing the block now stone", { 4, 8, 0 }, 4, true },
		{ "a half across two blocks, on the ground", { 20, 0, 12 }, 8, true },
		{ "a metre half a metre up, in two blocks, resting on nothing", { 48, 8, 48 }, 16, false },
		{ "a quarter where one is", { 0, 8, 0 }, 4, false },
		{ "a quarter into whole dirt", { 32, 4, 0 }, 4, false },
		{ "a quarter in the air, resting on nothing", { 0, 60, 0 }, 4, false },
	};
	for (const Case &c : cases) {
		const std::string what = c.what;
		CAPTURE(what);
		const peel::Box box{ c.at, c.at + v3s32(c.part - 1, c.part - 1, c.part - 1) };
		const auto shown = predicted(w, stone, box);
		const Resent resent(map);
		w.terra->cuts->place(w, &alice, placing(c.at, c.part));
		if (!shown || !c.placed) {
			// refused: the blocks it's in sent again as they are, whatever the client showed
			CHECK(resent.swaps == (int)record::blocks(box).size());
			continue;
		}
		CHECK(resent.swaps == 0);
		for (const auto &[p, s] : *shown) {
			CHECK(world.node(p) == "core:stone");
			const shape::Shape *now = map.getShape(p);
			CHECK((now ? *now == s : s.isWhole()));
		}
	}
}

namespace {
Json::Value placing(v3s32 at, int part)
{
	Json::Value place;
	place["at"] = Json::arrayValue;
	for (int c : { at.X, at.Y, at.Z })
		place["at"].append(c);
	place["part"] = part;
	place["axes"] = Json::arrayValue;
	for (int a : { 0, 2, 1 })
		place["axes"].append(a);
	return place;
}

std::optional<std::vector<std::pair<v3s16, shape::Shape>>> predicted(engine::World &w, content_t block, const peel::Box &box)
{
	Map &map = w.env->getMap();
	const NodeDefManager *ndef = w.nodes.get();
	std::vector<std::pair<v3s16, shape::Shape>> out;
	for (const v3s16 &p : record::blocks(box)) {
		const MapNode n = map.getNode(p);
		const shape::Shape *was = map.getShape(p);
		const cut::blocks::Room room = cut::blocks::room({ .features = ndef->get(n), .content = n.getContent(), .shape = was,
			.built = !map.getPlaced(p).empty() }, block);
		const std::optional<shape::Shape> s = cut::blocks::laid(was, room, p, box);
		if (!s)
			return std::nullopt;
		out.push_back({ p, *s });
	}
	return out;
}

u32 filled(Map &map, v3s16 p)
{
	const shape::Shape *s = map.getShape(p);
	return s ? s->count() : shape::CELLS;
}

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
