// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// A body finding its way (sprint 209) over blocks as they're laid and over real land: what navigate reads of a map
// block, and journeys walked by the mover a player has. WAY_JOURNEYS=1000 for the long run; 60 as a test.
#include "tests/game/check.h"

#include "tests/game/walked.h"
#include "tests/game/world.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/build/define/content/nodedef.h"
#include <chrono>
#include <cstdlib>
#include <random>

using game_test::TestWorld;
using game_test::Walked;
using namespace navigate;
namespace worlds = game_test::worlds;
using Why = Journey::Why;

namespace {

// A stone floor at y = 0, 24 nodes a side round the middle; its world.
TestWorld floored();
void laid(TestWorld &w, v3s16 a, v3s16 b, const std::string &name);
Goal at(v3s16 node) { return { .at = v3f(node.X, node.Y - 0.5f, node.Z) }; }
std::string said(const std::optional<Why> &why);
// Journeys between places picked at random round a world's spawn, one after another; or `only` one of them.
struct Crossed
{
	int makeable = 0, arrived = 0, hopeless = 0, unended = 0, wet = 0, plans = 0;
	float hardest = 0;
	double worst = 0, planning = 0;
};
Crossed crossed(const std::string &code, int journeys, std::optional<int> only);

} // namespace

TEST_CASE("a body goes round a wall it hasn't seen the end of")
{
	TestWorld w = floored();
	laid(w, { 4, 1, -9 }, { 4, 3, 6 }, "core:stone");
	Walked body({ .world = w.world(), .foot = { 0, 0.5f, 0 } });
	const Walked::Went went = body.go(at({ 9, 1, 0 }), 40);
	CHECK_MESSAGE(went.why == Why::Arrived, said(went.why), " after ", went.took, " s");
}

TEST_CASE("up steps a node high, and down off the top")
{
	TestWorld w = floored();
	for (s16 i = 1; i <= 4; i++)
		laid(w, { (s16)(2 + i), 1, -12 }, { 7, i, 12 }, "core:stone");
	Walked body({ .world = w.world(), .foot = { 0, 0.5f, 0 } });
	Walked::Went went = body.go(at({ 6, 5, 0 }), 30);
	CHECK_MESSAGE(went.why == Why::Arrived, said(went.why), " at ", body.foot().X, ",", body.foot().Y);
	went = body.go(at({ 11, 1, 0 }), 30);
	CHECK_MESSAGE(went.why == Why::Arrived, said(went.why), " at ", body.foot().X, ",", body.foot().Y);
	CHECK(went.hardest < 14);
}

TEST_CASE("across a gap it can leap, and not into one it can't")
{
	TestWorld w = floored();
	laid(w, { -12, 1, -12 }, { 2, 7, 12 }, "core:stone");
	laid(w, { 5, 1, -12 }, { 12, 7, 12 }, "core:stone"); // two open between
	Walked body({ .world = w.world(), .foot = { 0, 7.5f, 0 } });
	Walked::Went went = body.go(at({ 8, 8, 0 }), 30);
	CHECK_MESSAGE(went.why == Why::Arrived, said(went.why), " at ", body.foot().X, ",", body.foot().Y);
	laid(w, { 5, 1, -12 }, { 7, 7, 12 }, "air"); // five open
	Walked other({ .world = w.world(), .foot = { 0, 7.5f, 0 } });
	went = other.go(at({ 10, 8, 0 }), 120);
	CHECK_MESSAGE(went.why == Why::NoWay, said(went.why), " at ", other.foot().X, ",", other.foot().Y);
	CHECK(other.foot().Y > 7);
}

TEST_CASE("one that's caught hold of a ledge it can't get onto lets go, and goes on")
{
	TestWorld w = floored();
	laid(w, { -6, 1, 1 }, { 6, 4, 3 }, "core:stone");
	laid(w, { -6, 6, -1 }, { 6, 6, 3 }, "core:stone"); // a roof a node over the top: no room there
	Walked body({ .world = w.world(), .foot = { 0, 2.6f, 0.15f } });
	body.grab();
	const Walked::Went went = body.go(at({ 0, 1, -8 }), 30);
	CHECK(went.hung);
	CHECK_MESSAGE(went.why == Why::Arrived, said(went.why), " at ", body.foot().X, ",", body.foot().Y, ",", body.foot().Z);
}

TEST_CASE("walled in, it says there's no way, soon")
{
	TestWorld w = floored();
	laid(w, { -2, 1, -2 }, { 2, 4, 2 }, "core:stone");
	laid(w, { -1, 1, -1 }, { 1, 4, 1 }, "air");
	Walked body({ .world = w.world(), .foot = { 0, 0.5f, 0 } });
	const Walked::Went went = body.go(at({ 9, 1, 0 }), 40);
	CHECK_MESSAGE(went.why == Why::NoWay, said(went.why));
	CHECK(went.took < 15);
}

TEST_CASE("a wall put up in its way as it goes is gone round")
{
	TestWorld w = floored();
	Walked body({ .world = w.world(), .foot = { -8, 0.5f, 0 } });
	bool built = false;
	const Walked::Went went = body.go(at({ 8, 1, 0 }), 40, [&](float t) {
		if (built || t < 1)
			return;
		built = true;
		const s16 x = (s16)std::lround(body.foot().X) + 2;
		for (s16 z = -5; z <= 5; z++)
			for (s16 y = 1; y <= 3; y++) {
				w.set({ x, y, z }, "core:stone");
				body.changed({ x, y, z });
			}
	});
	CHECK_MESSAGE(went.why == Why::Arrived, said(went.why));
}

TEST_CASE("wedged in a crevice too steep to stand in, it's footing")
{
	// (found walking 2 km: carved ground, whose faces held it up while it fell for ever on the spot)
	TestWorld w = TestWorld::boot({ .world = worlds::Planet{ .code = "TF30.ZmxhdA.AwKAqoCAAWZAgICAgICAgICCVQ" } });
	w.spawn(); // (the atlas is laid out round it: before, what is here is elsewhere)
	const v3f in(-20223.60f, 71.48f, -30497.18f);
	w.load(nodeOf(in) - v3s16(20, 20, 20), nodeOf(in) + v3s16(20, 20, 20));
	Walked body({ .world = w.world(), .foot = in });
	body.settle();
	CAPTURE(body.foot().X);
	CAPTURE(body.foot().Y);
	CAPTURE(body.foot().Z);
	CHECK((body.foot() - in).getLength() < 0.3f);
	CHECK(body.stands());
}

TEST_CASE("over real land, a body gets where there's a way to get")
{
	// (WAY_CODE and WAY_JOURNEYS look at another; WAY_ONLY is one of its journeys, traced with WAY_TRACE)
	struct Land { std::string code; int journeys; };
	std::vector<Land> lands{ { "TF30.ZmxhdA", 25 }, { "TF30.Y3gyMzlqNHY", 15 } }; // a plain; hills with cliffs in them
	if (const char *code = std::getenv("WAY_CODE")) {
		const char *asked = std::getenv("WAY_JOURNEYS");
		lands = { { code, asked ? std::atoi(asked) : 40 } };
	}
	const char *only = std::getenv("WAY_ONLY");
	for (const Land &land : lands) {
		CAPTURE(land.code);
		const Crossed c = crossed(land.code, land.journeys, only ? std::optional(std::atoi(only)) : std::nullopt);
		MESSAGE(land.code, ": ", c.arrived, " of ", c.makeable, " makeable arrived, ", c.wet, " into water, ", c.hopeless, " with no way; the hardest landing ",
				c.hardest, " nodes/s; ", c.plans, " plans, ", c.planning / std::max(c.plans, 1), " ms each, ", c.worst, " the longest");
		CHECK(c.arrived >= c.makeable * 9 / 10);
		CHECK(c.hardest < 14); // where a fall begins to hurt
		CHECK(c.unended == 0);
		if (!only)
			CHECK(c.makeable > land.journeys / 2);
	}
}

namespace {

TestWorld floored()
{
	TestWorld w = TestWorld::boot({});
	w.load({ -16, -16, -16 }, { 15, 15, 15 });
	laid(w, { -12, 0, -12 }, { 12, 0, 12 }, "core:stone");
	return w;
}

void laid(TestWorld &w, v3s16 a, v3s16 b, const std::string &name)
{
	for (s16 x = a.X; x <= b.X; x++)
		for (s16 y = a.Y; y <= b.Y; y++)
			for (s16 z = a.Z; z <= b.Z; z++)
				w.set({ x, y, z }, name);
}

std::string said(const std::optional<Why> &why)
{
	if (!why)
		return "never ended";
	switch (*why) {
	case Why::Arrived: return "arrived";
	case Why::NoWay: return "no way";
	case Why::Stuck: return "stuck";
	case Why::GaveUp: return "gave up";
	case Why::Dropped: return "nowhere to stand";
	}
	return "?";
}

Crossed crossed(const std::string &code, int journeys, std::optional<int> only)
{
	TestWorld w = TestWorld::boot({ .world = worlds::Planet{ .code = code } });
	const v3s16 home = w.spawn();
	constexpr s16 WIDE = 56, HIGH = 40;
	w.load(home - v3s16(WIDE, HIGH, WIDE), home + v3s16(WIDE, HIGH, WIDE));
	Map &map = w.world().env->getMap();

	std::mt19937 random(209);
	const auto place = [&]() -> std::optional<v3s16> {
		std::uniform_int_distribution<int> across(-WIDE + 10, WIDE - 10);
		const s16 x = (s16)(home.X + across(random)), z = (s16)(home.Z + across(random));
		int open = 0; // over it: not in the rock
		for (s16 y = home.Y + HIGH - 6; y > home.Y - HIGH + 6; y--) {
			const ContentFeatures &f = w.world().nodes->get(map.getNode({ x, y, z }));
			if (f.liquid_move_physics || (f.walkable && open < 3))
				return std::nullopt;
			if (f.walkable)
				return v3s16(x, y + 1, z);
			open++;
		}
		return std::nullopt;
	};
	Able able;
	able.swims = false; // (swimming's the client's: tests/game/ways.cpp)
	Walked body({ .world = w.world(), .foot = v3f(home.X, home.Y, home.Z), .able = able });
	Crossed out;
	for (int i = 0, tried = 0; i < journeys && tried < journeys * 40; tried++) {
		const std::optional<v3s16> a = place(), b = place();
		if (!a || !b || (only && *only != i++))
			continue;
		i += !only;
		body.memory() = Memory();
		body.put(v3f(a->X, a->Y + 0.7f, a->Z)); // (natural ground stands up into the node over it)
		body.settle();                          // (a cliff's face isn't somewhere to start from: it's slid off)
		const Goal goal{ .at = v3f(b->X, b->Y - 0.5f, b->Z), .within = 1, .height = 1.6f };
		const bool can = body.known(goal).arrives();
		const Walked::Went went = body.go(goal, 900);
		out.hardest = std::max(out.hardest, went.hardest);
		out.worst = std::max(out.worst, went.worst);
		out.planning += went.planning;
		out.plans += went.replans;
		if (went.wet) {
			out.wet++;
			continue;
		}
		out.unended += !went.why;
		out.hopeless += !can;
		if (!can)
			continue;
		out.makeable++;
		out.arrived += went.why == Why::Arrived;
		if (went.why != Why::Arrived)
			MESSAGE("journey ", i, " from ", a->X, ",", a->Y, ",", a->Z, " to ", b->X, ",", b->Y, ",", b->Z, ": ", said(went.why), " at ",
					body.foot().X, ",", body.foot().Y, ",", body.foot().Z, " after ", went.took, " s");
	}
	return out;
}

} // namespace
