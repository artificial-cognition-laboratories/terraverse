// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Land made in any order is the same land (sprint 145, phase 3; was the land-order probe and its script): a client
// can only make the land itself if a block comes out the same whatever order it and its neighbours were made in. Two
// fresh worlds make the same square of blocks round spawn one at a time, in two orders, and every inner block's hash
// as it's made (MapBlock::natural) agrees; and a client's maker (build/make/maker) makes each byte for byte the
// server's. LAND_ORDERS: the two orders, "forward reverse" by default (a number is a shuffle by that seed).
#include "tests/game/check.h"

#include "src/engine/engine.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/build/make/maker/maker.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <random>
#include <sstream>

using game_test::TestWorld;
namespace worlds = game_test::worlds;

namespace {

constexpr s16 SIDE = 4;             // blocks either side of spawn's, across
constexpr s16 BELOW = 3, ABOVE = 2; // and under and over it

struct Made
{
	v3s16 middle;
	std::map<v3s16, u64> inner; // each inner block's hash: every neighbour made, in either order
	std::map<v3s16, u64> maker; // the same blocks by a client's maker, when asked
};
enum class Maker_ { No, Yes };
Made make(const std::string &order, Maker_ maker);
std::vector<v3s16> orderOf(v3s16 middle, const std::string &how);

} // namespace

TEST_CASE("land made in any order is the same land, and a client's maker makes it byte for byte")
{
	std::vector<std::string> orders;
	{
		const char *env = std::getenv("LAND_ORDERS");
		std::istringstream in(env && *env ? env : "forward reverse");
		for (std::string o; in >> o;)
			orders.push_back(o);
	}
	REQUIRE(orders.size() == 2);
	const Made first = make(orders[0], Maker_::Yes);
	const Made second = make(orders[1], Maker_::No);
	REQUIRE(first.middle == second.middle);
	int unlike = 0, differ = 0;
	for (const auto &[p, hash] : first.inner) {
		unlike += first.maker.at(p) != hash;
		differ += second.inner.at(p) != hash;
	}
	MESSAGE(first.inner.size(), " blocks; ", differ, " differ (", orders[0], " against ", orders[1], "); the maker's unlike ", unlike);
	CHECK(unlike == 0);
	CHECK(differ == 0);
}

namespace {

Made make(const std::string &order, Maker_ maker)
{
	TestWorld world = TestWorld::boot({ .world = worlds::Planet{ .code = "TF28.dGVycmE" } });
	engine::World &w = world.world();
	Made out{ .middle = getNodeBlockPos(world.spawn()), .inner = {}, .maker = {} };
	const v3s16 lo = (out.middle - v3s16(SIDE, BELOW, SIDE)) * MAP_BLOCKSIZE, hi = (out.middle + v3s16(SIDE, ABOVE, SIDE)) * MAP_BLOCKSIZE;
	world.keep(lo, hi); // (with no one near, the map lets blocks go)
	// one at a time, each asked once the last's made
	for (const v3s16 &b : orderOf(out.middle, order))
		world.load(b * MAP_BLOCKSIZE, b * MAP_BLOCKSIZE);
	std::lock_guard<std::mutex> lock(w.lock);
	for (s16 y = -BELOW + 1; y <= ABOVE - 1; y++)
		for (s16 z = -SIDE + 1; z <= SIDE - 1; z++)
			for (s16 x = -SIDE + 1; x <= SIDE - 1; x++) {
				const v3s16 p = out.middle + v3s16(x, y, z);
				MapBlock *b = w.env->getMap().getBlockNoCreateNoEx(p);
				REQUIRE(b);
				REQUIRE(b->natural); // taken as it was made
				out.inner[p] = b->natural;
			}
	if (maker == Maker_::Yes) {
		const std::unique_ptr<Maker> m = Maker::boot({ .gamedef = w.defs, .atlas = *w.atlas,
				.generator = Maker::settingsOf(*w.emerge->mgparams), .species = w.emerge->mgparams->species });
		for (const auto &[p, hash] : out.inner)
			if (!out.maker.count(p))
				for (const Maker::Made &made : m->chunk(p))
					out.maker[made.pos] = made.hash;
	}
	return out;
}

std::vector<v3s16> orderOf(v3s16 middle, const std::string &how)
{
	std::vector<v3s16> out;
	for (s16 y = -BELOW; y <= ABOVE; y++)
		for (s16 z = -SIDE; z <= SIDE; z++)
			for (s16 x = -SIDE; x <= SIDE; x++)
				out.push_back(middle + v3s16(x, y, z));
	if (how == "reverse")
		std::reverse(out.begin(), out.end());
	else if (how != "forward")
		std::shuffle(out.begin(), out.end(), std::mt19937(std::stoul(how)));
	return out;
}

} // namespace
