// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The world's matter in a real server (was tests/checks/matter.sh and its probe): a fire pit lit,
// a family block burning, and what's awake saved beside the world.
#include "tests/game/check.h"

#include "library/universe/matter/sandbox/sandbox.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include "src/engine/runtime/sim/rules/matter.h"
#include "src/engine/platform/system/filesys.h"
#include <set>

using game_test::TestGame;

namespace {

sandbox::Pos pos(v3s16 p)
{
	return { p.X, p.Y, p.Z };
}

// A clay pit with leaves (tinder) in it under a log, built at p.
void buildFirePit(TestGame &game, v3s16 p)
{
	for (s16 x = -1; x <= 1; x++)
		for (s16 z = -1; z <= 1; z++) {
			game.set(p + v3s16(x, 0, z), "core:clay");
			for (s16 y = 1; y <= 2; y++)
				if (x != 0 || z != 0)
					game.set(p + v3s16(x, y, z), "core:clay");
		}
	game.set(p + v3s16(0, 1, 0), "core:leaves");
	game.set(p + v3s16(0, 2, 0), "core:log");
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
	TestGame game = TestGame::boot({});
	const v3s16 pit(0, 10, 0);
	game.load(pit - v3s16(3, 2, 3), pit + v3s16(3, 6, 3));
	buildFirePit(game, pit);

	ServerMatter &matter = serverMatterStarted(&game.server());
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

	CHECK(game.node(tinder) != "core:leaves");
	CHECK(hottest >= 800); // a flame, not a smoulder
	CHECK((seen.count("wood_burns") || seen.count("methane_burns") || seen.count("carbon_monoxide_burns")));
}

TEST_CASE("peat is mostly quartz, and heated, its organic part burns")
{
	TestGame game = TestGame::boot({});
	const v3s16 at(6, 10, 0);
	game.load(at, at);
	game.set(at, "core:soil", peat());

	ServerMatter &matter = serverMatterStarted(&game.server());
	const auto before = matter.world->inspect(pos(at));
	REQUIRE(before);
	REQUIRE(before->main >= 0);
	CHECK(matter.table.substances().at(before->main).id == "silica");

	matter.world->heat(pos(at), 900);
	bool burned = false;
	for (int second = 0; second < 300 && !burned; second++) {
		matter.world->step(1);
		for (const auto &[p, reaction] : matter.world->happened()) {
			const std::string &id = matter.table.reactions().at(reaction).id;
			burned |= p.x == at.X && p.y == at.Y && p.z == at.Z && (id == "wood_burns" || id == "wood_chars");
		}
	}
	CHECK(burned);
}

TEST_CASE("what's awake in the matter is saved beside the world")
{
	TestGame game = TestGame::boot({});
	const v3s16 at(0, 10, 0);
	game.load(at, at);
	game.set(at, "core:log");

	ServerMatter &matter = serverMatterStarted(&game.server());
	matter.world->heat(pos(at), 600);
	matter.world->step(1);
	serverMatterSave(&game.server());

	CHECK(fs::PathExists(game.folder() + DIR_DELIM "matter.bin"));
}
