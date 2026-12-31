// Terraverse: ways that are made: dug and built, and gone round when that's quicker.
#include "library/universe/entities/navigate/tests/course.h"

using namespace course;
using works::May;
using works::Work;

namespace {

May digs(float rock, int builds = 0)
{
	May may{ .digs = std::vector<float>(256, 0.f), .builds = builds };
	may.digs['#'] = rock;
	return may;
}
works::Way over(const Course &c, const May &may) { return works::way(c.window(), c.ask(), may); }

} // namespace

TEST_CASE("a wall with no way round is dug through, two high, and no more than that")
{
	const Course c = make({ { "S..#..G", "...#..." }, { "...#...", "...#..." }, { "...#...", "...#..." }, { "...#...", "...#..." } });
	const works::Way w = over(c, digs(1));
	REQUIRE(w.arrives);
	CHECK(w.digs == 2);
	CHECK(w.builds == 0);
	REQUIRE(w.first);
	CHECK(w.first->stand.X == 2);
	CHECK(w.first->clear.size() == 2);
	CHECK(w.first->to.X == 3);
	CHECK_FALSE(over(c, digs(0)).arrives); // it mayn't dig that
}

TEST_CASE("a short way round is walked, and nothing's touched")
{
	const works::Way w = over(make({ { "S.#..G", "..#...", "......" }, { "..#...", "..#...", "......" }, { "..#...", "..#...", "......" } }), digs(3));
	REQUIRE(w.arrives);
	CHECK(w.digs == 0);
	CHECK_FALSE(w.first);
}

TEST_CASE("a cliff four high is got up by steps dug in it, or by a pillar when it has the blocks")
{
	const Course c = make({ { "S..####" }, { "...####" }, { "...####" }, { "...####" }, { "......G" } });
	const works::Way dug = over(c, digs(0.5f));
	REQUIRE(dug.arrives);
	CHECK(dug.digs > 2);
	const works::Way built = over(c, digs(0, 8));
	REQUIRE(built.arrives);
	CHECK(built.digs == 0);
	CHECK(built.builds >= 2);
	CHECK_FALSE(over(c, digs(0, 1)).arrives); // one block isn't enough
}

TEST_CASE("a chasm too wide to leap is bridged, block by block against the last")
{
	// (six deep and seven across, sheer)
	Layers layers(6, { "#.......#" });
	layers.push_back({ "S.......G" });
	const Course c = make(layers);
	const works::Way w = over(c, digs(0, 10));
	REQUIRE(w.arrives);
	CHECK(w.builds >= 4);
	REQUIRE(w.first);
	CHECK(w.first->fill == Work::Fill::Beside);
	CHECK(w.first->filled.Y == 5);
}

TEST_CASE("out of a pit it was shut in, and never into what's under water")
{
	const works::Way out = over(make({ { "#S#" }, { "#.#" }, { "###" }, { "G.." } }), digs(1));
	CHECK(out.arrives);
	// the one wall between it and the goal holds back water: over the top or not at all
	const works::Way wet = over(make({ { "S#~#G" }, { ".#~#." }, { ".#~#." }, { ".#~#." }, { ".#~#." } }), digs(1));
	if (wet.first)
		for (const v3s16 &p : wet.first->clear)
			CHECK(p.X != 1);
}
