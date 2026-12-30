// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Arms (sprint 154; was tests/checks/arms.sh and its probe), the arms mod's, so a TestGame's. High over a planet's
// spawn, in clear air, a range is built of stone: a rifle shot at a wall stops on it, having lost a little speed to
// the air; a pistol shot straight up is spent before it comes down; one fired level drops. A charge's blast cuts a
// cube; one set off beside another sets that one off too; a zombie shot in the head takes more than in the legs; a
// grenade bursts; the spouts pour water and lava, which land as the world's matter, set timber alight, and put out.
#include "tests/game/check.h"

#include "library/universe/matter/matter/matter.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/game/arms/arms.h"
#include "src/engine/runtime/game/creatures/creatures.h"
#include "src/engine/runtime/sim/rules/matter.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include <algorithm>
#include <cmath>

using game_test::Mods;
using game_test::TestGame;
namespace worlds = game_test::worlds;

namespace {

constexpr s16 UP = 40;   // nodes over spawn the range is built: clear air round it
constexpr s16 WALL = 20; // nodes from where the rifle's fired to its wall
constexpr s16 CUBE = 4;  // the blasted cube's half side

// A range high over spawn, loaded and kept active; where it's centred.
struct Range
{
	TestGame game;
	v3s16 at;
};
Range range();
int whole(TestGame &game, v3s16 lo, v3s16 hi, const std::string &name);
void cover(TestGame &game, v3s16 lo, v3s16 hi, const std::string &name);
v3f centre(v3s16 p) { return v3f(p.X, p.Y, p.Z); }
// The most of what `at` says about a pad's cells, on and just over it.
template <class At> double overPad(v3s16 pad, const At &at);

} // namespace

TEST_CASE("the arms mod's guns shoot through the air, its charges blast, and a head takes more than legs")
{
	auto [game, at] = range();
	engine::World &w = game.world();
	arms::Arms *arms = w.terra->arms.get();
	REQUIRE(arms);
	const arms::Table &t = arms->table;
	CHECK(t.guns.size() > 50);
	for (const char *gun : { "arms:m1911", "arms:kar98k", "arms:m1897", "arms:m4a1", "arms:rpg7" })
		CHECK(t.guns.count(gun));
	for (const char *grenade : { "arms:m67", "arms:molotov", "arms:smoke" })
		CHECK(t.grenades.count(grenade));
	CHECK(t.detonators.count("arms:detonator"));
	const auto c4 = t.charges.find(w.nodes->getId("arms:c4"));
	REQUIRE(c4 != t.charges.end());

	// a rifle at a wall
	cover(game, at + v3s16(WALL, -3, -3), at + v3s16(WALL + 1, 3, 3), "core:stone");
	const arms::Shot &rifle = t.guns.at("arms:kar98k").shot;
	const auto wall = arms->shots.fire(centre(at), v3f(1, 0, 0), rifle, nullptr, arms::Shots::Seen::Traced);
	CHECK(wall.ended == arms::Shots::Ended::Block);
	CHECK(std::fabs(wall.at.X - (at.X + WALL - 0.5f)) < 1);
	CHECK(wall.speed < rifle.speed); // having lost a little speed to the air
	CHECK(wall.speed > rifle.speed * 0.9f);

	// a pistol straight up, and level
	const arms::Shot &pistol = t.guns.at("arms:m1911").shot;
	const auto up = arms->shots.fire(centre(at), v3f(0, 1, 0), pistol, nullptr, arms::Shots::Seen::Unseen);
	CHECK(up.ended == arms::Shots::Ended::Spent);
	CHECK(up.at.Y - at.Y > 100);
	const auto level = arms->shots.fire(centre(at), v3f(-1, 0, 0), pistol, nullptr, arms::Shots::Seen::Unseen);
	CHECK(level.at.Y < at.Y - 1);

	// a charge's blast in a cube of stone, and of dirt
	const double joules = c4->second.joules;
	for (const auto &[cube, name] : { std::pair{ at + v3s16(0, 0, 24), "core:stone" }, std::pair{ at + v3s16(24, 0, 24), "core:dirt" } }) {
		CAPTURE(name);
		const v3s16 lo = cube - v3s16(CUBE, CUBE, CUBE), hi = cube + v3s16(CUBE, CUBE, CUBE);
		cover(game, lo, hi, name);
		game.set(cube, "air");
		const int was = whole(game, lo, hi, name);
		arms->blasts.release(centre(cube), joules);
		CHECK(whole(game, lo, hi, name) < was);
	}

	// one charge set off beside another (touching: a front 2 m off is too weak to set one off)
	const v3s16 first = at + v3s16(0, 0, -24), second = first + v3s16(1, 0, 0);
	game.set(first, "arms:c4");
	game.set(second, "arms:c4");
	arms->charges.placed(first, "test");
	arms->charges.placed(second, "test");
	const auto mine = arms->charges.of("test", centre(first), 100);
	REQUIRE(mine.size() == 2);
	CHECK(mine.front() == first); // nearest first
	game.set(first, "air");
	arms->charges.forget(first);
	arms->blasts.release(centre(first), joules);
	CHECK(game.node(second) != "arms:c4");
	CHECK(arms->charges.of("test", centre(first), 100).empty());

	// a zombie shot in the head, and one in the legs (sprint 185)
	const auto shotAt = [&](v3s16 stand, float share) -> int {
		cover(game, stand + v3s16(-2, -1, -2), stand + v3s16(2, -1, 2), "core:stone");
		EntitySAO *z = creatures::Creatures::hatch(*w.env, {.species = "fauna:zombie", .feet = intToFloat(stand, BS) - v3f(0, BS / 2, 0)});
		REQUIRE(z);
		w.env->step(0.05f); // (activated: its box and health set)
		aabb3f box{ v3f(), v3f() };
		z->getCollisionBox(&box);
		const float y = (box.MinEdge.Y + share * (box.MaxEdge.Y - box.MinEdge.Y)) / BS;
		const int was = z->getHP();
		arms->shots.fire(v3f(stand.X - 6, y, stand.Z), v3f(1, 0, 0), pistol, nullptr, arms::Shots::Seen::Unseen);
		const int took = was - (int)z->getHP();
		z->markForRemoval();
		return took;
	};
	const int head = shotAt(at + v3s16(-24, 0, 24), 0.92f), legs = shotAt(at + v3s16(-24, 0, -24), 0.2f);
	CHECK(legs > 0);
	CHECK(head > legs);

	// a grenade bursts (that it does, without throwing, is all that's asked)
	const v3s16 floor = at + v3s16(-24, -2, 0);
	cover(game, floor - v3s16(3, 0, 3), floor + v3s16(3, 0, 3), "core:stone");
	arms->throws.burst("arms:m67", centre(floor + v3s16(0, 1, 0)));
}

TEST_CASE("a shot goes on through a plank, slower, and stops in stone; one that stops at the first thing it meets does")
{
	auto [game, at] = range();
	arms::Arms *arms = game.world().terra->arms.get();
	REQUIRE(arms);
	const arms::Shot &rifle = arms->table.guns.at("arms:kar98k").shot;
	cover(game, at + v3s16(6, -2, -2), at + v3s16(6, 2, 2), "materials:timber");
	cover(game, at + v3s16(WALL, -3, -3), at + v3s16(WALL + 1, 3, 3), "core:stone");
	const auto on = arms->shots.fire(centre(at), v3f(1, 0, 0), rifle, nullptr, arms::Shots::Seen::Unseen);
	CHECK(on.at.X > at.X + WALL - 1);
	CHECK(on.speed < rifle.speed * 0.9f);
	const auto first = arms->shots.fire(centre(at), v3f(1, 0, 0), rifle, nullptr, arms::Shots::Seen::Unseen, arms::Shots::Landing::NOW,
			arms::Shots::Stops::AT_FIRST);
	CHECK(first.at.X < at.X + 6);

	// as thick, in steel: it's what a block's of that stops a shot, not how it's dug
	cover(game, at + v3s16(6, -2, -2), at + v3s16(6, 2, 2), "materials:steel");
	CHECK(arms->shots.fire(centre(at), v3f(1, 0, 0), rifle, nullptr, arms::Shots::Seen::Unseen).at.X < at.X + 6);
}

TEST_CASE("a grenade's blast hurts the creature by it, and less the one across the field")
{
	auto [game, at] = range();
	engine::World &w = game.world();
	arms::Arms *arms = w.terra->arms.get();
	REQUIRE(arms);
	const auto stood = [&](v3s16 stand) {
		cover(game, stand + v3s16(-2, -1, -2), stand + v3s16(2, -1, 2), "core:stone");
		EntitySAO *z = creatures::Creatures::hatch(*w.env, {.species = "fauna:zombie", .feet = intToFloat(stand, BS) - v3f(0, BS / 2, 0)});
		REQUIRE(z);
		w.env->step(0.05f);
		return z;
	};
	EntitySAO *near = stood(at + v3s16(2, 0, 0)), *far = stood(at + v3s16(24, 0, 0));
	const int near_was = near->getHP(), far_was = far->getHP();
	arms->blasts.release(centre(at), arms->table.grenades.at("arms:m67").burst.joules);
	CHECK((int)near->getHP() < near_was);
	CHECK((int)far->getHP() == far_was);
}

TEST_CASE("the spouts pour water and lava that land as the world's matter: lava lights timber, water puts it out")
{
	auto [game, at] = range();
	engine::World &w = game.world();
	arms::Arms *arms = w.terra->arms.get();
	REQUIRE(arms);
	CHECK(arms->table.spouts.count("arms:water_gun"));
	CHECK(arms->table.spouts.count("arms:lava_thrower"));
	const v3s16 wet = at + v3s16(24, -2, 0), hot = at + v3s16(24, -2, 24), wood = at + v3s16(24, -2, -24);
	for (const v3s16 pad : { wet, hot, wood }) {
		cover(game, pad - v3s16(6, -1, 6), pad + v3s16(6, 6, 6), "air"); // whatever the land had there
		cover(game, pad - v3s16(4, 0, 4), pad + v3s16(4, 0, 4), pad == wood ? "materials:timber" : "core:stone");
	}
	// from 4 m back and 2 up, aimed a little down at the pad's middle
	const v3f aim = v3f(4, -1.5f, 0).normalize();
	for (int k = 0; k < 40; k++) {
		arms->spouts.loose("arms:water_gun", centre(wet + v3s16(-4, 2, 0)), aim);
		arms->spouts.loose("arms:lava_thrower", centre(hot + v3s16(-4, 2, 0)), aim);
		arms->spouts.loose("arms:lava_thrower", centre(wood + v3s16(-4, 2, 0)), aim);
	}
	CHECK(arms->spouts.flying() == 120);
	ServerMatter &m = serverMatterStarted(w);
	const auto kelvin = [&m](sandbox::Pos p) { return m.world->temperature(p); };
	game.run(1);
	CHECK(overPad(hot, kelvin) > 700); // hot as it lands
	game.run(3);
	CHECK(arms->spouts.flying() == 0);
	const auto &all = m.table.substances();
	const size_t water = size_t(std::find_if(all.begin(), all.end(), [](const matter::Substance &s) { return s.id == "water"; }) - all.begin());
	double poured = 0;
	overPad(wet, [&](sandbox::Pos p) {
		if (const auto mix = m.world->mixture(p))
			poured += mix->amounts[water];
		return 0.0;
	});
	CHECK(poured > 40 * 0.08 * 55 * 0.5); // mol: about the 40 * 0.08 * 55.5 poured
	CHECK(overPad(hot, kelvin) > 400); // and still hot, cooling on the stone
	const auto burning = [&] {
		int n = 0;
		overPad(wood, [&](sandbox::Pos p) {
			const auto cell = m.world->inspect(p);
			n += cell && cell->flame;
			return 0.0;
		});
		return n;
	};
	REQUIRE(burning() > 0); // lava on timber sets it alight
	// water poured on what's burning puts it out: aimed at each, from above it, ten seconds of it
	overPad(wood, [&](sandbox::Pos p) {
		if (const auto cell = m.world->inspect(p); cell && cell->flame)
			for (int k = 0; k < 150; k++)
				arms->spouts.loose("arms:water_gun", v3f(p.x, p.y + 3, p.z), v3f(0, -1, 0));
		return 0.0;
	});
	game.run(6);
	CHECK(burning() == 0);
}

namespace {

Range range()
{
	TestGame game = TestGame::boot({ .world = worlds::Planet{ .code = "TF30.dGVycmE" }, .mods = Mods::Official });
	const v3s16 at = game.spawn() + v3s16(0, UP, 0);
	game.load(at - v3s16(48, 16, 48), at + v3s16(48, 16, 48));
	game.keep(at - v3s16(48, 16, 48), at + v3s16(48, 16, 48));
	return { std::move(game), at };
}

// The nodes of that block in the box still whole: neither gone nor cut at sixteenths.
int whole(TestGame &game, v3s16 lo, v3s16 hi, const std::string &name)
{
	int n = 0;
	for (s16 y = lo.Y; y <= hi.Y; y++)
		for (s16 z = lo.Z; z <= hi.Z; z++)
			for (s16 x = lo.X; x <= hi.X; x++) {
				const v3s16 p(x, y, z);
				const shape::Shape *s = game.world().env->getMap().getShape(p);
				n += game.node(p) == name && (!s || *s == shape::Shape::whole());
			}
	return n;
}

void cover(TestGame &game, v3s16 lo, v3s16 hi, const std::string &name)
{
	for (s16 y = lo.Y; y <= hi.Y; y++)
		for (s16 z = lo.Z; z <= hi.Z; z++)
			for (s16 x = lo.X; x <= hi.X; x++)
				game.set(v3s16(x, y, z), name);
}

template <class At>
double overPad(v3s16 pad, const At &at)
{
	double most = 0;
	for (s16 x = -4; x <= 4; x++)
		for (s16 y = 0; y <= 2; y++)
			for (s16 z = -4; z <= 4; z++)
				most = std::max(most, (double)at(sandbox::Pos{ pad.X + x, pad.Y + y, pad.Z + z }));
	return most;
}

} // namespace
