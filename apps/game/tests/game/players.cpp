// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// A world's players with no client: bodies in it (TestWorld::join), and what the world tells them (told).
#include "tests/game/check.h"

#include "src/engine/runtime/state/world/objects/player_sao.h"
#include <algorithm>

using game_test::TestWorld;
namespace worlds = game_test::worlds;

namespace {
bool heard(const std::vector<std::string> &told, const std::string &line)
{
	return std::find(told.begin(), told.end(), line) != told.end();
}
} // namespace

TEST_CASE("a player joins a world as a body where they're put")
{
	TestWorld world = TestWorld::boot({ .world = worlds::Flat{} });
	world.load({ -2, -1, -2 }, { 2, 3, 2 });
	PlayerSAO &alice = world.join("alice", { 0, 1, 0 });
	CHECK(alice.getBasePosition() == v3f(0, 1, 0) * BS);
	CHECK(alice.getHP() > 0);
	CHECK_THROWS(world.join("alice", { 1, 1, 0 }));
}

TEST_CASE("a player hurt is told so")
{
	TestWorld world = TestWorld::boot({ .world = worlds::Flat{} });
	world.load({ -2, -1, -2 }, { 2, 3, 2 });
	PlayerSAO &bob = world.join("bob", { 0, 1, 0 });
	bob.setHP((s32)bob.getHP() - 4, PlayerHPChangeReason(PlayerHPChangeReason::FALL));
	CHECK(heard(world.told(), "hurt bob"));
}

TEST_CASE("where damage is off, a player can't be hurt")
{
	engine::WorldSettings safe;
	safe.rules.damage = false;
	TestWorld world = TestWorld::boot({ .world = worlds::Flat{}, .settings = safe });
	world.load({ -2, -1, -2 }, { 2, 3, 2 });
	PlayerSAO &carol = world.join("carol", { 0, 1, 0 });
	const u16 was = carol.getHP();
	carol.setHP((s32)was - 4, PlayerHPChangeReason(PlayerHPChangeReason::FALL));
	CHECK(carol.getHP() == was);
	CHECK_FALSE(heard(world.told(), "hurt carol"));
}
