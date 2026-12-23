// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The world's matter, on the engine's world alone (was tests/checks/matter.sh and its probe): a fire pit lit,
// a family block burning, and what's awake saved beside the world.
#include "tests/game/check.h"

#include "library/universe/matter/sandbox/sandbox.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include "src/engine/runtime/sim/rules/matter.h"
#include "src/engine/platform/system/filesys.h"
#include <set>

using game_test::TestWorld;

namespace {

sandbox::Pos pos(v3s16 p)
{
	return { p.X, p.Y, p.Z };
}

// A clay pit with leaves (tinder) in it under a log, built at p.
void buildFirePit(TestWorld &world, v3s16 p)
{
	for (s16 x = -1; x <= 1; x++)
		for (s16 z = -1; z <= 1; z++) {
			world.set(p + v3s16(x, 0, z), "core:clay");
			for (s16 y = 1; y <= 2; y++)
				if (x != 0 || z != 0)
					world.set(p + v3s16(x, y, z), "core:clay");
		}
	world.set(p + v3s16(0, 1, 0), "core:leaves");
	world.set(p + v3s16(0, 2, 0), "core:log");
}

// The soil's point that's peat: its most organic, and little clay.
u8 peat()
{
	for (int i = 0; i < terragen::SOIL_POINTS; i++) {
		const terragen::Soil s = terragen::soilPoint((uint8_t)i);
		if ((double)s.organic / terragen::ONE >= 0.3 && (double)s.clay / terragen::ONE < 0.25)
			return (u8)i;
	}
	FAIL("no soil point is peat");
	return 0;
}

} // namespace

TEST_CASE("an ember lights the tinder in a fire pit, and it burns")
{
	TestWorld world = TestWorld::boot({});
	const v3s16 pit(0, 10, 0);
	world.load(pit - v3s16(3, 2, 3), pit + v3s16(3, 6, 3));
	buildFirePit(world, pit);

	ServerMatter &matter = serverMatterStarted(world.world());
	const v3s16 tinder = pit + v3s16(0, 1, 0);
	matter.world->heat(pos(tinder), 750); // an ember

	double hottest = 0;
	std::set<std::string> seen;
	for (int second = 0; second < 1800; second++) {
		matter.world->step(1);
		for (const auto &a : matter.world->awake(pos(pit - v3s16(3, 2, 3)), pos(pit + v3s16(3, 8, 3))))
			hottest = std::max(hottest, a.temperature);
		for (const auto &[p, reaction] : matter.world->happened())
			seen.insert(matter.table.reactions().at(reaction).id);
	}

	CHECK(world.node(tinder) != "core:leaves");
	// a flame feeding itself past the ember that lit it (sprint 194 split wood into cellulose, lignin and
	// hemicellulose, and leaves hold little of it: their flame peaks near 770 K, where it was over 800)
	CHECK(hottest > 760);
	CHECK((seen.count("wood_burns") || seen.count("methane_burns") || seen.count("carbon_monoxide_burns")));
}

TEST_CASE("peat is mostly humus, and heated, its organic part burns")
{
	TestWorld world = TestWorld::boot({});
	const v3s16 at(6, 10, 0);
	world.load(at, at);
	world.set(at, "core:soil", peat());

	ServerMatter &matter = serverMatterStarted(world.world());
	const auto before = matter.world->inspect(pos(at));
	REQUIRE(before);
	REQUIRE(before->main >= 0);
	// since sprint 194 a soil point is its rock's weathered minerals and humus: peat's largest part is its humus
	CHECK(matter.table.substances().at(before->main).id == "humus");

	matter.world->heat(pos(at), 900);
	bool burned = false;
	for (int second = 0; second < 300 && !burned; second++) {
		matter.world->step(1);
		for (const auto &[p, reaction] : matter.world->happened()) {
			const std::string &id = matter.table.reactions().at(reaction).id;
			burned |= p.x == at.X && p.y == at.Y && p.z == at.Z && (id == "humus_burns" || id == "wood_burns" || id == "wood_chars");
		}
	}
	CHECK(burned);
}

TEST_CASE("what's awake in the matter is saved beside the world")
{
	TestWorld world = TestWorld::boot({});
	const v3s16 at(0, 10, 0);
	world.load(at, at);
	world.set(at, "core:log");

	ServerMatter &matter = serverMatterStarted(world.world());
	matter.world->heat(pos(at), 600);
	matter.world->step(1);
	serverMatterSave(world.world());

	CHECK(fs::PathExists(world.folder() + DIR_DELIM "matter.bin"));
}
