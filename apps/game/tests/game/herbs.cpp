// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Most land is grassed, and the small plants grow where they belong (sprint 193): on a few worlds, round each spawn,
// most turf keeps wild plants on its quarter grid, and more than a handful of kinds grow there.
#include "tests/game/check.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/game/crops/crops.h"
#include <algorithm>
#include <map>
#include <set>

using game_test::TestWorld;
namespace worlds = game_test::worlds;

namespace {

constexpr s16 SIDE = 3, BELOW = 2, ABOVE = 2; // map blocks round spawn's

struct Count
{
	int turf = 0, planted = 0;
	std::set<u8> kinds;
	int stature[3] = { 0, 0, 0 }, among = 0, spots = 0;
	std::set<std::string> amongKinds;
	std::map<std::string, int> amongCount;
};
Count count(const std::string &code);

} // namespace

TEST_CASE("most turf is grassed, by more than a few kinds of plant")
{
	for (const char *code : { "TF30.dGVycmE", "TF30.YWxwaGE", "TF30.YmV0YQ", "TF30.Z2FtbWE" }) {
		const Count c = count(code);
		MESSAGE(std::string(code), ": ", c.planted, " of ", c.turf, " turf nodes planted, ", c.kinds.size(), " kinds; of ", c.spots,
				" plants, short/medium/tall ", c.stature[0], "/", c.stature[1], "/", c.stature[2], ", among them ", c.among, " (",
				c.amongKinds.size(), " kinds)");
		{
			std::vector<std::pair<int, std::string>> top;
			for (const auto &[id, n] : c.amongCount)
				top.push_back({ n, id });
			std::sort(top.rbegin(), top.rend());
			std::string line;
			for (size_t i = 0; i < top.size() && i < 14; i++)
				line += top[i].second + " " + std::to_string(top[i].first) + ", ";
			MESSAGE("among: ", line);
		}
		if (c.turf < 200)
			continue; // (spawn on rock, sand or snow: nothing to say)
		CHECK(c.planted * 10 >= c.turf * 6);
		CHECK(c.kinds.size() >= 4);
	}
}

namespace {

Count count(const std::string &code)
{
	TestWorld world = TestWorld::boot({ .world = worlds::Planet{ .code = code } });
	engine::World &w = world.world();
	const v3s16 middle = getNodeBlockPos(world.spawn());
	const v3s16 lo = (middle - v3s16(SIDE, BELOW, SIDE)) * MAP_BLOCKSIZE;
	const v3s16 hi = (middle + v3s16(SIDE, ABOVE, SIDE)) * MAP_BLOCKSIZE + v3s16(MAP_BLOCKSIZE - 1);
	world.keep(lo, hi);
	world.load(lo, hi);
	Count out;
	const crops::Crops table = crops::Crops::boot(crops::Crops::shipped());
	std::lock_guard<std::mutex> lock(w.lock);
	Map &map = w.env->getMap();
	const NodeDefManager *ndef = w.defs.ndef();
	for (s16 z = lo.Z; z <= hi.Z; z++)
		for (s16 x = lo.X; x <= hi.X; x++)
			for (s16 y = hi.Y - 1; y > lo.Y; y--) {
				const MapNode n = map.getNode(v3s16(x, y, z));
				if (n.getContent() == CONTENT_AIR || n.getContent() == CONTENT_IGNORE)
					continue;
				const std::string &name = ndef->get(n).name;
				if (name.find("soil") == std::string::npos && name.find("dirt") == std::string::npos &&
						name.find("grass") == std::string::npos)
					break; // (rock, sand, water, snow, a plant's wood: not turf)
				out.turf++;
				const v3s16 p(x, y, z);
				MapBlock *b = map.getBlockNoCreateNoEx(getNodeBlockPos(p));
				const plot::Plot *plot = b ? b->m_plots.get(p - getNodeBlockPos(p) * MAP_BLOCKSIZE) : nullptr;
				if (plot && !plot->empty()) {
					out.planted++;
					for (const plot::Spot &s : plot->spots)
						if (!s.empty()) {
							out.kinds.insert(s.plant);
							out.spots++;
							const crops::Plant *pl = table.of(s);
							if (pl && pl->stature >= 0)
								out.stature[pl->stature]++;
							else if (pl) {
								out.among++;
								out.amongKinds.insert(pl->id);
								out.amongCount[pl->id]++;
							}
						}
				}
				break;
			}
	return out;
}

} // namespace
