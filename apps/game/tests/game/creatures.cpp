// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Creatures (sprint 177; was tests/checks/creatures.sh and its probe), the fauna mod's, so a TestGame's: its species
// are the game's, each with an egg; an egg hatches one where it's placed, it wanders and stays on its feet, it's
// saved as itself, and punched it runs, and dies.
#include "tests/game/check.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/tool.h"
#include "src/engine/runtime/game/creatures/creatures.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/game/pointing/pointedthing.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"

using game_test::Mods;
using game_test::TestGame;
namespace worlds = game_test::worlds;

namespace {

const v3s16 O(0, 10, 0);
constexpr s16 FIELD = 14;

TestGame pen();
std::vector<EntitySAO *> creaturesNear(engine::World &w, v3s16 p, float radius);
// What lies about the pen, each item's own state one after another.
std::string dropped(engine::World &w);

} // namespace

TEST_CASE("the fauna mod's species are the game's, each with an egg; the first enemies hostile")
{
	TestGame game = TestGame::boot({ .mods = Mods::Official });
	engine::World &w = game.world();
	const creatures::Creatures *all = w.terra->creatures.get();
	REQUIRE(all);
	REQUIRE(all->species("fauna:deer"));
	CHECK(all->species("fauna:crow"));
	CHECK(w.defs.idef()->isKnown("fauna:deer_egg"));
	CHECK(w.defs.idef()->isKnown("fauna:crow_egg"));
	CHECK(all->hatches("fauna:deer_egg") == std::optional<std::string>("fauna:deer"));
	CHECK_FALSE(all->hatches("core:stone"));
	// the first enemies (sprint 179): two-legged, and hostile; what had no temper, shy
	const creatures::Species *zombie = all->species("fauna:zombie"), *skeleton = all->species("fauna:skeleton");
	REQUIRE(zombie);
	CHECK(skeleton);
	CHECK(zombie->body.creature.plan == fauna::Plan::Biped);
	CHECK(zombie->temper == creatures::Temper::Hostile);
	CHECK(all->species("fauna:deer")->temper == creatures::Temper::Shy);
}

TEST_CASE("an egg hatches a deer, which wanders on its feet, is saved as itself, runs when punched and dies")
{
	TestGame game = pen();
	engine::World &w = game.world();
	ItemStack egg("fauna:deer_egg", 3, 0, w.defs.idef());
	const PointedThing floor(O + v3s16(0, -1, 0), O, O + v3s16(0, -1, 0), v3f(0, -0.5f, 0), v3f(0, 1, 0), 0, 1, PointabilityType::POINTABLE);
	REQUIRE(interact::place(w, nullptr, egg, floor));
	CHECK(egg.count == 2);
	const auto found = creaturesNear(w, O, 2);
	REQUIRE(found.size() == 1);
	EntitySAO *deer = found.front();
	const v3f hatched = deer->getBasePosition() / BS;
	const ObjectProperties &p = deer->properties();
	CHECK(p.visual == OBJECTVISUAL_CREATURE);
	CHECK(creatures::specimen::fromLine(p.creature).preset == "deer"); // its body a deer's, whole
	CHECK(deer->getHP() >= 5);
	CHECK(deer->getHP() <= 20);

	// left a while, it wanders and stays on its feet on the floor
	float lowest = 1e9f, highest = -1e9f, farthest = 0;
	for (int s = 0; s < 40; s++) {
		game.run(0.5f);
		REQUIRE_FALSE(deer->isGone());
		const v3f at = deer->getBasePosition() / BS;
		lowest = std::min(lowest, at.Y);
		highest = std::max(highest, at.Y);
		farthest = std::max(farthest, v3f(at.X - hatched.X, 0, at.Z - hatched.Z).getLength());
	}
	CHECK(farthest > 1);
	CHECK(lowest > O.Y - 0.6f);
	CHECK(highest < O.Y + 0.2f);
	std::string saved;
	deer->getStaticData(&saved);
	CHECK(saved.find("fauna:deer") != std::string::npos);
	CHECK(saved.find("seed") != std::string::npos);

	// punched by a stick-like hand, it loses health and runs; punched enough, it's gone
	const ToolCapabilities hand(1.0f, 1, ToolGCMap(), DamageGroup{ { "fleshy", 3 } });
	const v3f before = deer->getBasePosition();
	const u16 hp = deer->getHP();
	deer->punch(v3f(1, 0, 0), hand, nullptr, 10, 0);
	CHECK(deer->getHP() == hp - 3);
	game.run(2);
	CHECK((deer->getBasePosition() - before).getLength() / BS > 3);
	for (int i = 0; i < 20 && !deer->isGone(); i++)
		deer->punch(v3f(1, 0, 0), hand, nullptr, 10, 0);
	CHECK(deer->isGone());
}

namespace {

// A stone floor walled round, open above, kept active.
TestGame pen()
{
	TestGame game = TestGame::boot({ .mods = Mods::Official });
	const v3s16 lo = O - v3s16(FIELD + 2, 4, FIELD + 2), hi = O + v3s16(FIELD + 2, 8, FIELD + 2);
	game.load(lo, hi);
	game.keep(lo, hi);
	for (s16 x = -FIELD; x <= FIELD; x++)
		for (s16 z = -FIELD; z <= FIELD; z++) {
			const bool wall = std::abs(x) == FIELD || std::abs(z) == FIELD;
			game.set(O + v3s16(x, -1, z), "core:stone");
			for (s16 y = 0; y < 3; y++)
				if (wall)
					game.set(O + v3s16(x, y, z), "core:stone");
		}
	return game;
}

std::vector<EntitySAO *> creaturesNear(engine::World &w, v3s16 p, float radius)
{
	std::vector<ServerActiveObject *> near;
	w.env->getObjectsInsideRadius(near, intToFloat(p, BS), radius * BS, [](ServerActiveObject *o) {
		return !o->isGone() && o->getType() == ACTIVEOBJECT_TYPE_LUAENTITY &&
				static_cast<EntitySAO *>(o)->getName() == creatures::KIND;
	});
	std::vector<EntitySAO *> out;
	for (ServerActiveObject *o : near)
		out.push_back(static_cast<EntitySAO *>(o));
	return out;
}

std::string dropped(engine::World &w)
{
	std::vector<ServerActiveObject *> near;
	w.env->getObjectsInsideRadius(near, intToFloat(O, BS), 2 * FIELD * BS, [](ServerActiveObject *o) {
		return !o->isGone() && o->getType() == ACTIVEOBJECT_TYPE_LUAENTITY &&
				static_cast<EntitySAO *>(o)->getName() == "__builtin:item";
	});
	std::string all;
	for (ServerActiveObject *o : near) {
		std::string state;
		o->getStaticData(&state);
		all += state;
	}
	return all;
}

} // namespace

TEST_CASE("shears take a sheep's fleece and leave it alive, once till it's grown back")
{
	TestGame game = pen();
	engine::World &w = game.world();
	const creatures::Species *sheep = w.terra->creatures->species("fauna:sheep");
	REQUIRE(sheep);
	REQUIRE(sheep->fleece);
	CHECK(sheep->fleece->wool.item == "fauna:wool");
	CHECK(sheep->fleece->days > 0);
	CHECK_FALSE(w.terra->creatures->species("fauna:deer")->fleece);

	PlayerSAO &ann = game_test::land::join(w, "ann", v3f(O.X + 1, O.Y, O.Z), 9001);
	EntitySAO *one = creatures::Creatures::hatch(*w.env, { .species = "fauna:sheep", .feet = intToFloat(O, BS), .origin = creatures::Origin::Egg });
	REQUIRE(one);
	const u16 health = one->getHP();
	const auto clip = [&] {
		const std::string before = dropped(w);
		ItemStack selected, hand;
		const ItemStack tool = ann.getWieldedItem(&selected, &hand);
		one->punch(v3f(1, 0, 0), tool.getToolCapabilities(w.items.get(), &hand), &ann, 10, 0);
		return dropped(w).size() > before.size();
	};
	ann.setWieldedItem(ItemStack("tools:iron_shears", 1, 0, w.items.get()));
	CHECK(clip());
	CHECK(dropped(w).find("fauna:wool") != std::string::npos);
	CHECK(one->getHP() == health);
	ItemStack held;
	ann.getWieldedItem(&held);
	CHECK(held.wear > 0);
	CHECK_FALSE(clip()); // shorn already
	CHECK(one->getHP() == health);
	ann.setWieldedItem(ItemStack());
	(void)clip();
	CHECK(one->getHP() < health); // a fist's a blow

	// killed with a knife in hand, it leaves the most it can
	ann.setWieldedItem(ItemStack("tools:iron_knife", 1, 0, w.items.get()));
	const ToolCapabilities killing(1.0f, 1, ToolGCMap(), DamageGroup{ { "fleshy", 1000 } });
	one->punch(v3f(1, 0, 0), killing, &ann, 10, 0);
	CHECK(one->isGone());
	CHECK(dropped(w).find("fauna:bone 2") != std::string::npos);
}

TEST_CASE("a creature leaves what its species drops where it dies; one a mod's game put there leaves nothing")
{
	TestGame game = pen();
	engine::World &w = game.world();
	const auto kill = [&](creatures::Origin origin) {
		EntitySAO *sheep = creatures::Creatures::hatch(*w.env, { .species = "fauna:sheep", .feet = intToFloat(O, BS), .origin = origin });
		REQUIRE(sheep);
		game.run(0.5f);
		const ToolCapabilities killing(1.0f, 1, ToolGCMap(), DamageGroup{ { "fleshy", 1000 } });
		sheep->punch(v3f(1, 0, 0), killing, nullptr, 10, 0);
		CHECK(sheep->isGone());
		game.run(0.2f);
	};
	kill(creatures::Origin::Mod);
	CHECK(dropped(w).empty());
	kill(creatures::Origin::Egg);
	const std::string left = dropped(w);
	CAPTURE(left);
	CHECK(left.find("fauna:wool") != std::string::npos);
	CHECK(left.find("fauna:hide") != std::string::npos);
	CHECK(left.find("fauna:bone") != std::string::npos);
	CHECK(left.find("fauna:horn") == std::string::npos);
}
