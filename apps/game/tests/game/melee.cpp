// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Fighting by hand (sprint 208), with a TestGame's official weapons: a form's reach, sweep and critical blows, its
// harm by its material, where a blow lands, and a guard that turns what comes from the front.
#include "tests/game/check.h"

#include "src/engine/build/define/forms/forms.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/game/creatures/creatures.h"
#include "src/engine/runtime/game/melee/melee.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "tests/game/land.h"
#include <chrono>
#include <thread>

using game_test::Mods;
using game_test::TestGame;
namespace worlds = game_test::worlds;

namespace {

constexpr s16 UP = 1; // the ground's top is 0: feet on it
constexpr float RESTED = 10; // s since the last blow: at full strength

TestGame meadow()
{
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official });
	game.load(v3s16(-32, -16, -32), v3s16(32, 32, 32));
	game.keep(v3s16(-32, -16, -32), v3s16(32, 32, 32));
	return game;
}

EntitySAO &sheep(engine::World &w, float x, float z)
{
	EntitySAO *one = creatures::Creatures::hatch(*w.env, { .species = "fauna:sheep", .feet = v3f(x, UP - 0.5f, z) * BS, .origin = creatures::Origin::Mod });
	REQUIRE(one);
	one->setHP(10000, PlayerHPChangeReason(PlayerHPChangeReason::SET_HP));
	return *one;
}

// `p` looking along +z, holding `item`
void holding(engine::World &w, PlayerSAO &p, const std::string &item)
{
	p.setPlayerYaw(0);
	p.setLookPitch(0);
	p.setWieldedItem(item.empty() ? ItemStack() : ItemStack(item, 1, 0, w.items.get()));
}

} // namespace

TEST_CASE("a weapon fights as its form does, as heavy as what it's of")
{
	TestGame game = meadow();
	engine::World &w = game.world();
	const auto fight = [&](const std::string &item) {
		REQUIRE(w.items->isKnown(item));
		return w.terra->forms->fight(w.items->get(item));
	};
	CHECK(fight("tools:steel_spear").reach > fight("tools:steel_longsword").reach);
	CHECK(fight("tools:steel_longsword").reach > fight("tools:steel_dagger").reach);
	CHECK(fight("tools:steel_dagger").crit > fight("tools:steel_longsword").crit);
	CHECK(fight("tools:steel_greatsword").arc > 0);
	CHECK(fight("tools:steel_mace").blunt > 0.5f);
	CHECK(fight("tools:steel_longsword").blunt == 0);
	CHECK(fight("tools:wood_club").kg < 0.5f * fight("tools:steel_club").kg);
	CHECK(fight("arms:machete").guard > 0);
	CHECK(fight("").kg == 0);
	CHECK(w.items->get("tools:flint_spear").range == doctest::Approx(fight("tools:flint_spear").reach));

	// a warhammer shoves harder than a dagger, and leaves what it hits reeling
	PlayerSAO &ann = game_test::land::join(w, "ann", v3f(0, UP, 0), 9001);
	holding(w, ann, "tools:steel_warhammer");
	const auto hammer = w.terra->melee->shove(ann, 70);
	holding(w, ann, "tools:steel_dagger");
	const auto dagger = w.terra->melee->shove(ann, 70);
	CHECK(hammer.hard > dagger.hard);
	CHECK(hammer.staggers > 0.3f);
	CHECK(dagger.staggers == 0);
}

TEST_CASE("a sweep takes what's beside its mark, and a critical blow takes more")
{
	TestGame game = meadow();
	engine::World &w = game.world();
	PlayerSAO &ann = game_test::land::join(w, "ann", v3f(0, UP, 0), 9001);
	EntitySAO &mark = sheep(w, 0, 2), &beside = sheep(w, 1.5f, 2.4f), &behind = sheep(w, 0, -2);
	const s32 full = mark.getHP();
	const auto strike = [&](const std::string &item) {
		for (EntitySAO *one : { &mark, &beside, &behind })
			one->setHP(full, PlayerHPChangeReason(PlayerHPChangeReason::SET_HP));
		holding(w, ann, item);
		CHECK(w.terra->melee->strike(ann, mark, RESTED) > 0);
	};
	strike("tools:steel_greatsword");
	CHECK(mark.getHP() < full);
	CHECK(beside.getHP() < full);
	CHECK(beside.getHP() > mark.getHP());
	CHECK(behind.getHP() == full);
	strike("tools:steel_spear");
	CHECK(mark.getHP() < full);
	CHECK(beside.getHP() == full);

	// every blow critical, against none that could be
	stats::Stats sure;
	sure.crit_chance = 1;
	w.stats.set("ann", sure);
	strike("tools:steel_spear");
	const s32 critical = full - mark.getHP();
	sure.crit_chance = -1;
	w.stats.set("ann", sure);
	strike("tools:steel_spear");
	CHECK(critical > 1.4f * (full - mark.getHP()));
}

TEST_CASE("a guard held up turns a blow from the front: all of it raised in time, a share after, and none from behind")
{
	TestGame game = meadow();
	engine::World &w = game.world();
	PlayerSAO &ann = game_test::land::join(w, "ann", v3f(0, UP, 0), 9001);
	EntitySAO &ahead = sheep(w, 0, 2), &behind = sheep(w, 0, -2);
	const auto struck = [&](EntitySAO &by, bool by_hand = true) {
		ann.setHPRaw(20);
		PlayerHPChangeReason why(PlayerHPChangeReason::PLAYER_PUNCH, &by);
		why.by_hand = by_hand;
		why.by = { .cut = 1 };
		ann.setHP(10, why);
		return 20 - ann.getHP();
	};
	holding(w, ann, "tools:steel_greatsword");
	CHECK(struck(ahead) == 10);
	ann.getPlayer()->control.place = true;
	w.terra->melee->step();
	CHECK(struck(ahead) == 0); // parried
	CHECK(struck(behind) == 10);
	CHECK(struck(ahead, false) == 10); // a shot goes by it
	std::this_thread::sleep_for(std::chrono::milliseconds(300));
	w.terra->melee->step();
	const s32 held = struck(ahead);
	CHECK(held > 2);
	CHECK(held < 7);
	ann.getPlayer()->control.place = false;
	w.terra->melee->step();
	CHECK(struck(ahead) == 10);
	ItemStack sword;
	ann.getWieldedItem(&sword);
	CHECK(sword.wear > 0);
}
