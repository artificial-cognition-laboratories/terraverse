// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Building at quarters (sprint 202): what a floor costs, laid on the metre grid as whole blocks and half a metre off it
// by parts, as a camp on the land is: the server's time for each place, what each sends its players (the map's edit
// events, as Server sends them), and what the blocks cost to save. The numbers are said; each case checks the floor
// is what was asked, and that off the grid it costs within its budget of on it.
#include "tests/game/check.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/content/nodemetadata.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/platform/base/serialization.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/game/pointing/pointedthing.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "library/universe/form/cut/cut.h"
#include <algorithm>
#include <set>
#include <chrono>
#include <sstream>

using game_test::TestWorld;
namespace worlds = game_test::worlds;

namespace {

constexpr s16 SIDE = 16; // the floor: SIDE × SIDE metres, in map block (0, 0, 0)

// What laying a floor cost.
struct Cost
{
	double median_us = 0, worst_us = 0; // the server's time for each place
	size_t events = 0;                   // map edits sent to players, all told
	size_t wire = 0;                     // their bytes, as Server sends each
	size_t saved = 0;                    // the floor's blocks, as saved (compressed)
};

// The map's edit events as Server sends them, and their bytes (server.cpp, Server::sendMapEdits: each action's sent as
// it's done, reading the map as it's left; a node goes with its shape, which then isn't sent again).
class Heard : public MapEventReceiver
{
public:
	explicit Heard(Map &map) : m_map(map) { m_map.addEventReceiver(this); }
	~Heard() { m_map.removeEventReceiver(this); }
	Heard(const Heard &) = delete;
	Heard &operator=(const Heard &) = delete;

	void onMapEditEvent(const MapEditEvent &event) override { m_queue.push_back(event); }
	// What's queued, sent (after each action, as the server does).
	void flush();
	size_t events = 0, bytes = 0;

private:
	Map &m_map;
	std::vector<MapEditEvent> m_queue;
};

// The floor, laid; its cost.
Cost onGrid(TestWorld &world);
Cost offGrid(TestWorld &world);
// The bytes of the floor's blocks, as saved.
size_t saved(Map &map);
// A world with ground to build on: dirt, whole or (half) its lower half at y 0.
TestWorld grounded(bool half);
std::string said(const char *what, const Cost &c);

} // namespace

TEST_CASE("a floor half a metre off the grid, by parts, against the same on it: what each costs (measured)")
{
	TestWorld on_world = grounded(false);
	const Cost on = onGrid(on_world);
	TestWorld off_world = grounded(true);
	const Cost off = offGrid(off_world);
	MESSAGE(said("on the grid ", on));
	MESSAGE(said("off the grid", off));
	// the budgets (sprint 202's baseline: 6 packets and 702 bytes a place off the grid, 2797 bytes saved; 12.6 us): a
	// place half a metre up is in two blocks, each sent as one packet with its shape, and one with what's placed in it
	const size_t places = SIDE * SIDE;
	CHECK(on.events == places);
	CHECK(off.events <= places * 4);
	CHECK(off.wire <= places * 128);
	CHECK(off.saved <= 2048);
	CHECK(off.median_us < 100); // (loose: the machine's other work moves it; it was 8 us)
	// the floors are what was laid
	for (s16 x = 0; x < SIDE; x++)
		for (s16 z = 0; z < SIDE; z++) {
			CHECK(on_world.node({ x, 1, z }) == "core:stone");
			CHECK(off_world.node({ x, 0, z }) == "core:stone");
			CHECK(off_world.node({ x, 1, z }) == "core:stone");
		}
}

namespace {

void Heard::flush()
{
	const auto shapeBytes = [&](v3s16 p) {
		const shape::Shape *s = m_map.getShape(p);
		if (!s)
			return size_t(0);
		std::ostringstream os(std::ios::binary);
		s->serialize(os);
		return os.str().size();
	};
	std::set<v3s16> shaped;
	for (const MapEditEvent &event : m_queue) {
		switch (event.type) {
		case MEET_ADDNODE:
		case MEET_SWAPNODE:
			events++;
			bytes += 2 + 6 + MapNode::serializedLength(SER_FMT_VER_HIGHEST_WRITE) + 1 + 1;
			if (m_map.getNode(event.p).getContent() == event.n.getContent()) {
				bytes += shapeBytes(event.p);
				shaped.insert(event.p);
			}
			break;
		case MEET_REMOVENODE:
			events++;
			bytes += 2 + 6;
			break;
		case MEET_SHAPE:
			if (shaped.count(event.p))
				break;
			events++;
			bytes += 2 + 6 + 1 + shapeBytes(event.p);
			break;
		case MEET_BLOCK_NODE_METADATA_CHANGED:
			events++;
			bytes += 2 + 6;
			if (const NodeMetadata *meta = m_map.getNodeMetadata(event.p)) {
				std::ostringstream os(std::ios::binary);
				meta->serialize(os, SER_FMT_VER_HIGHEST_WRITE, false);
				bytes += os.str().size();
			}
			break;
		case MEET_PLACED: {
			events++;
			std::ostringstream os(std::ios::binary);
			record::Placed::serializeNode(os, event.p, m_map.getPlaced(event.p));
			bytes += 2 + 6 + 2 + os.str().size();
			break;
		}
		default:
			break;
		}
	}
	m_queue.clear();
}

TestWorld grounded(bool half)
{
	TestWorld world = TestWorld::boot({ .world = worlds::Flat{ .ground = "core:stone", .top = -1 } });
	world.load({ -1, -1, -1 }, { SIDE, 3, SIDE });
	Map &map = world.world().env->getMap();
	shape::Shape lower;
	for (s32 y = 0; y < shape::STEPS / 2; y++)
		for (s32 z = 0; z < shape::STEPS; z++)
			lower.setRow(y, z, 0xffff);
	for (s16 x = 0; x < SIDE; x++)
		for (s16 z = 0; z < SIDE; z++) {
			world.set({ x, 0, z }, "core:dirt");
			if (half)
				map.setShape({ x, 0, z }, lower);
		}
	return world;
}

template <class Place>
Cost laid(TestWorld &world, Place place)
{
	engine::World &w = world.world();
	Map &map = w.env->getMap();
	PlayerSAO &alice = world.join("alice", { 0, 2, 0 });
	std::vector<double> times;
	Cost cost;
	{
		Heard heard(map);
		for (s16 x = 0; x < SIDE; x++)
			for (s16 z = 0; z < SIDE; z++) {
				alice.setBasePosition(v3f(x, 2, z - 2) * BS); // (within reach)
				alice.setWieldedItem(ItemStack("core:stone", 99, 0, w.defs.idef()));
				const auto began = std::chrono::steady_clock::now();
				place(w, alice, x, z);
				times.push_back(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - began).count());
				heard.flush();
			}
		cost.events = heard.events;
		cost.wire = heard.bytes;
	}
	std::sort(times.begin(), times.end());
	cost.median_us = times[times.size() / 2];
	cost.worst_us = times.back();
	cost.saved = saved(map);
	return cost;
}

Cost onGrid(TestWorld &world)
{
	// a whole block on the dirt's top, as Luanti places it
	return laid(world, [](engine::World &w, PlayerSAO &who, s16 x, s16 z) {
		ItemStack stack("core:stone", 1, 0, w.defs.idef());
		const v3s16 under(x, 0, z), above(x, 1, z);
		const PointedThing on(under, above, under, v3f(x, 0.5f, z) * BS, v3f(0, 1, 0), 0, 0, PointabilityType::POINTABLE);
		REQUIRE(interact::place(w, &who, stack, on));
	});
}

Cost offGrid(TestWorld &world)
{
	// a metre by parts from half a metre up: on the cut dirt, taking it, and half into the block over it
	return laid(world, [](engine::World &w, PlayerSAO &who, s16 x, s16 z) {
		Json::Value place;
		place["at"] = Json::arrayValue;
		for (int c : { x * 16, 8, z * 16 })
			place["at"].append(c);
		place["part"] = 16;
		place["axes"] = Json::arrayValue;
		for (int a : { 0, 2, 1 })
			place["axes"].append(a);
		w.terra->cuts->place(w, &who, place);
	});
}

size_t saved(Map &map)
{
	size_t bytes = 0;
	for (s16 by = 0; by <= 0; by++) {
		MapBlock *block = map.getBlockNoCreateNoEx({ 0, by, 0 });
		REQUIRE(block);
		std::ostringstream os(std::ios::binary);
		block->serialize(os, SER_FMT_VER_HIGHEST_WRITE, true, -1);
		bytes += os.str().size();
	}
	return bytes;
}

std::string said(const char *what, const Cost &c)
{
	std::ostringstream os;
	os << what << ": " << c.median_us << " us a place (worst " << c.worst_us << "), " << c.events << " edits sent, "
	   << c.wire << " bytes on the wire (" << c.wire / (SIDE * SIDE) << " a place), " << c.saved << " bytes saved";
	return os.str();
}

} // namespace
