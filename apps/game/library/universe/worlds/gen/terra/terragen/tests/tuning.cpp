// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/terragen/tests/support.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/climate/water.h"

// The generator and the lab read a value by one rule: the header's shipped
// field is what tune::parse makes of the text it was generated from.
TEST_CASE("TuningShippedIsItsText")
{
	const tuning::Tuning shipped;
	for (const tuning::Knob &k : tuning::KNOBS) {
		CAPTURE(k.name);
		REQUIRE_EQ(k.read(shipped), ::tune::parse(k.value, k.kind));
		REQUIRE(::tune::parse(k.min, k.kind) <= k.read(shipped));
		REQUIRE(k.read(shipped) <= ::tune::parse(k.max, k.kind));
	}
}

TEST_CASE("TuningParse")
{
	using ::tune::Kind;
	using ::tune::parse;
	REQUIRE_EQ(parse("1/160", Kind::Fix), ratio(1, 160));
	REQUIRE_EQ(parse("8/10", Kind::Fix), ratio(8, 10));
	REQUIRE_EQ(parse("0.8", Kind::Fix), ratio(8, 10));
	REQUIRE_EQ(parse(".25", Kind::Fix), ONE / 4);
	REQUIRE_EQ(parse("-0.5", Kind::Fix), -ONE / 2);
	REQUIRE_EQ(parse("-1/3", Kind::Fix), ratio(-1, 3));
	REQUIRE_EQ(parse("24", Kind::Fix), toFix(24));
	REQUIRE_EQ(parse("-7", Kind::Int), -7);
	REQUIRE_THROWS_AS(parse("", Kind::Fix), std::invalid_argument);
	REQUIRE_THROWS_AS(parse("1.5", Kind::Int), std::invalid_argument);
	REQUIRE_THROWS_AS(parse("1/0", Kind::Fix), std::invalid_argument);
	REQUIRE_THROWS_AS(parse("2e3", Kind::Fix), std::invalid_argument);
	REQUIRE_THROWS_AS(parse("40000", Kind::Fix), std::invalid_argument); // past a fix's range
}

// A shipped world keeps the key it always had; a tuned one is kept apart,
// its grid only when a grid knob changed
TEST_CASE("TuningKeys")
{
	const std::string text = "TF30.dGVycmE";
	const WorldCode shipped = WorldCode::decode(text);
	REQUIRE_EQ(shipped.key(), text);

	auto world = std::make_shared<tuning::Tuning>();
	world->detail.metres += 100;
	const WorldCode detailed = WorldCode::decode(text, world);
	REQUIRE_NE(detailed.key(), shipped.key());
	REQUIRE_EQ(detailed.grid_key, shipped.grid_key);

	auto grid = std::make_shared<tuning::Tuning>();
	grid->water.river_to = toFix(8);
	const WorldCode rivers = WorldCode::decode(text, grid);
	REQUIRE_NE(rivers.key(), shipped.key());
	REQUIRE_NE(rivers.grid_key, shipped.grid_key);
	REQUIRE_NE(rivers.key(), detailed.key());
	// (what the knob decides follows it)
	REQUIRE_NE(water::riverThreshold(rivers), water::riverThreshold(shipped));

	// the same values, made apart: one key
	REQUIRE_EQ(WorldCode::decode(text, std::make_shared<tuning::Tuning>()).key(), text);
	// and every body of a tuned system carries it
	for (const BodyWorld &b : bodyWorlds(rivers, Atlas::standard(rivers.size / (2 * M_PI))))
		REQUIRE_EQ(b.code.tuning, rivers.tuning);
}
