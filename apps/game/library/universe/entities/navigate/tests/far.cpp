// Terraverse: somewhere far, by tiles.
#include "library/universe/entities/navigate/navigate.h"
#include "library/vendors/doctest/doctest.h"

using namespace navigate;

TEST_CASE("far's straight there till something's shut, and the goal itself once it's near")
{
	const Far far;
	const v3f goal(2000, 0, 0);
	const std::optional<v3f> to = far.toward({ 0, 0, 0 }, goal);
	REQUIRE(to);
	CHECK(to->X == doctest::Approx(Far::AHEAD));
	CHECK(to->Z == 0);
	CHECK(*far.toward({ 1980, 0, 0 }, goal) == goal);
}

TEST_CASE("a wall found shut a tile at a time is gone round, never given up on while there's a way")
{
	// a wall at x = 100, from z = −200 to 90: walked at, shut, and walked round
	Far far;
	v3f at(8, 0, 8);
	const v3f goal(300, 0, 8);
	const auto blocked = [](const v3f &a, const v3f &b) { return (a.X < 100) != (b.X < 100) && a.Z > -200 && a.Z < 90 && b.Z > -200 && b.Z < 90; };
	int legs = 0;
	for (; legs < 400 && (goal - at).getLength() > 1; legs++) {
		const std::optional<v3f> to = far.toward(at, goal);
		REQUIRE(to);
		if (blocked(at, *to))
			far.shut(at, *to);
		else
			at = *to;
	}
	CHECK((goal - at).getLength() <= 1);
	CHECK(legs < 120);
}

TEST_CASE("shut in all round, there's no way")
{
	Far far;
	const v3f at(8, 0, 8);
	for (const auto &way : WAYS)
		far.shut(at, at + v3f(way[0] * 16.f, 0, way[1] * 16.f));
	CHECK_FALSE(far.toward(at, { 300, 0, 8 }));
}
