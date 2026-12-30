// Terraverse: a route over each thing that's awkward to get by, with the answer known.
#include <algorithm>
#include "library/universe/entities/navigate/tests/course.h"

using namespace course;
using End = plan::Route::End;

TEST_CASE("open ground is one straight walk")
{
	const plan::Route r = make({ { "S.......G", ".........", "........." } }).route();
	CHECK(r.end == End::Reaches);
	CHECK(r.steps.size() == 2);
	CHECK(r.left < 0.5f);
}

TEST_CASE("a wall's gone round, and its corner isn't cut")
{
	const Course c = make({ { "S.#..G", "..#...", "..#...", "......" }, { "..#...", "..#...", "..#...", "......" } });
	const plan::Route r = c.route();
	REQUIRE(r.end == End::Reaches);
	const Window w = c.window();
	const Moves moves(w, {});
	for (size_t i = 1; i < r.steps.size(); i++)
		CHECK_MESSAGE(moves.straight(r.steps[i - 1].at, r.steps[i].at), "step ", i);
}

TEST_CASE("a wall with no way round has none: it says so, and how near it got")
{
	const plan::Route r = make({ { "S..#..G", "...#..." }, { "...#...", "...#..." }, { "...#...", "...#..." } }).route();
	CHECK(r.end == End::Short);
	CHECK(r.steps.back().at.node.X == 2);
	CHECK(r.left == doctest::Approx(4).epsilon(0.1));
}

TEST_CASE("a block is jumped onto, two are hauled up, three aren't")
{
	const plan::Route up = make({ { "S.##", "..##" }, { "...G", "...." } }).route();
	CHECK(up.end == End::Reaches);
	CHECK(count(up, How::Jump) == 1);
	const plan::Route two = make({ { "S.##" }, { "..##" }, { "...G" } }).route();
	CHECK(two.end == End::Reaches);
	CHECK(count(two, How::Haul) == 1);
	CHECK(make({ { "S.##" }, { "..##" }, { "..##" }, { "...G" } }).route().end == End::Short);
}

TEST_CASE("half a block and a stair are walked up")
{
	const plan::Route slab = make({ { "S._#", ".._#" }, { "...G", "...." } }).route();
	CHECK(slab.end == End::Reaches);
	CHECK(count(slab, How::Jump) == 0);
	const plan::Route stair = make({ { "S./###", "../###" }, { ".../##", ".../##" }, { ".....G", "......" } }).route();
	CHECK(stair.end == End::Reaches);
	CHECK(count(stair, How::Jump) == 0);
}

TEST_CASE("a fence isn't jumped, nor a jump made under a low roof")
{
	CHECK(make({ { "S.|.G" }, { "....." }, { "....." } }).route().end == End::Short);
	CHECK(make({ { "S.##" }, { "...G" }, { "####" } }).route().end == End::Short);
}

TEST_CASE("a gap one high isn't gone through, two is")
{
	CHECK(make({ { "S...G" }, { "..#.." }, { "..#.." }, { "..#.." } }).route().end == End::Short);
	CHECK(make({ { "S...G" }, { "....." }, { "..#.." } }).route().end == End::Reaches);
}

TEST_CASE("a fall it can take is taken, one it can't isn't")
{
	const plan::Route low = make({ { "##...", "##..." }, { "##...", "##..." }, { "##..G", "##..." }, { "S....", "....." } }).route();
	CHECK(low.end == End::Short); // (the goal's in the air)
	const plan::Route r = make({ { "##..G" }, { "##..." }, { "##..." }, { "S...." } }).route();
	CHECK(r.end == End::Reaches);
	CHECK(count(r, How::Drop) == 1);
	const std::vector<std::string> wall{ "##...." };
	CHECK(make({ { "##...G" }, wall, wall, wall, wall, wall, wall, { "S....." } }).route().end == End::Short);
}

TEST_CASE("a narrow gap over a long fall is leapt, a wide one isn't")
{
	const auto chasm = [](const char *floor, const char *top) {
		return make({ { floor }, { floor }, { floor }, { floor }, { floor }, { floor }, { floor }, { top } }).route();
	};
	const plan::Route narrow = chasm("##..##", "S....G");
	CHECK(narrow.end == End::Reaches);
	CHECK(count(narrow, How::Leap) == 1);
	CHECK(chasm("##....##", "S......G").end == End::Short);
	// over there seen, but not what's under it: nothing to leap at
	CHECK(count(chasm("##..??", "S....G"), How::Leap) == 0);
}

TEST_CASE("lava's never walked in, and kept away from")
{
	CHECK(make({ { "S.!.G" } }).route().end == End::Short);
	const plan::Route r = make({ { "S..!..G", "...!...", ".......", ".......", "......." } }).route();
	REQUIRE(r.end == End::Reaches);
	int least = 0;
	for (const plan::Step &s : r.steps)
		least = std::max(least, (int)s.at.node.Z);
	CHECK(least >= 3);
}

TEST_CASE("deep water's swum when it's that or not, and gone round when round is near")
{
	const plan::Route over = make({ { "##~~~##" }, { "##~~~##" }, { "S.....G" } }).route();
	CHECK(over.end == End::Reaches);
	CHECK(count(over, How::Swim) >= 2);
	Course round = make({ { "##~~~##", "##~~~##", "#######" }, { "S.....G", ".......", "......." } });
	CHECK(count(round.route(), How::Swim) == 0);
	const Course sea = make({ { "##~~~##" }, { "##~~~##" }, { "S.....G" } });
	plan::Ask no = sea.ask();
	no.able.swims = false;
	no.able.leap = 2;
	no.able.haul = 0;
	CHECK(plan::route(sea.window(), no).end == End::Short);
}

TEST_CASE("a ladder's climbed, up and down")
{
	const Layers up{ { "S.H#", "...#" }, { "..H#", "...#" }, { "..H#", "...#" }, { "...G", "...." } };
	const plan::Route r = make(up).route();
	CHECK(r.end == End::Reaches);
	CHECK(count(r, How::Climb) >= 3);
	Course back = make(up);
	std::swap(back.start, back.goal);
	CHECK(back.route().end == End::Reaches);
}

TEST_CASE("a shut door's opened, where it's the way")
{
	// the leaf's along the door's −z side: in from above
	const plan::Route r = make({ { ".S.", "#D#", ".G." }, { "...", "#D#", "..." } }).route();
	REQUIRE(r.end == End::Reaches);
	REQUIRE(count(r, How::Door) == 1);
	for (const plan::Step &s : r.steps)
		if (s.how == How::Door)
			CHECK(s.door == v3s16(1, 0, 1));
}

TEST_CASE("what it hasn't seen is tried, dearer than what it has")
{
	const Layers dark{ { "S.???.G", "..???.." }, { "..???..", "..???.." } };
	const plan::Route r = make(dark).route();
	CHECK(r.end == End::Guesses);
	const plan::Route round = make({ { "S.???.G", "......." }, { "..???..", "......." } }).route();
	CHECK(round.end == End::Reaches);
}

TEST_CASE("it isn't dropped where there's no way back from, for what's only guessed at")
{
	// off a ledge three high, unseen past it; or down its side a step at a time, to the same
	const Layers steps{ { "###..???", "###..???" }, { "###..???", "#....???" }, { "###..???", ".....???" }, { "S....???", ".....???" } };
	const auto falls = [](const Layers &l, v3s16 to) {
		Course c = make(l);
		c.goal = to;
		int most = 0;
		const plan::Route r = c.route();
		REQUIRE(r.end == End::Guesses);
		for (size_t i = 1; i < r.steps.size(); i++)
			most = std::max(most, r.steps[i - 1].at.node.Y - r.steps[i].at.node.Y);
		return most;
	};
	CHECK(falls(steps, { 7, 0, 0 }) <= 2);
}

TEST_CASE("the ground's edge is a wall, but to what's past it")
{
	const Layers seam{ { "S..E??G" }, { "...E???" } };
	CHECK(make(seam).route().end == End::Short);
	const Course c = make(seam);
	plan::Ask a = c.ask();
	a.goal.crosses = true;
	const plan::Route r = plan::route(c.window(), a);
	REQUIRE(r.end == End::Guesses);
	// gone into, not stopped short of to look at: it's never seen over
	const auto into = std::find_if(r.steps.begin(), r.steps.end(), [](const plan::Step &s) { return s.at.node.X == 3; });
	REQUIRE(into != r.steps.end());
	CHECK(!into->guessed);
}

TEST_CASE("a way that wouldn't go isn't tried again")
{
	Course c = make({ { "S.G", "..." } });
	plan::Ask a = c.ask();
	a.shut = { { v3s16(0, 0, 0), v3s16(1, 0, 0) } };
	const plan::Route r = plan::route(c.window(), a);
	REQUIRE(r.end == End::Reaches);
	CHECK(r.steps[1].at.node != v3s16(1, 0, 0));
}

TEST_CASE("nowhere to stand is said, not guessed at")
{
	Course c = make({ { "S.G" } });
	plan::Ask a = c.ask();
	a.from = v3f(1, 30, 0);
	c.start = v3s16(1, 30, 0);
	for (s16 y = 20; y < 40; y++)
		for (s16 x = -2; x < 5; x++)
			for (s16 z = -2; z < 5; z++)
				c.memory.set({ x, y, z }, cell('.'));
	CHECK(plan::route(c.window(), a).end == End::Nowhere);
}

TEST_CASE("under a sixth of the pull it falls further and leaps wider")
{
	const Able moon = Able::under(1.62f);
	CHECK(moon.drop > 5 * Able{}.drop);
	CHECK(moon.leap == 6);
	CHECK(Able::under(9.81f).drop == Able{}.drop);
	CHECK(Able::under(9.81f).leap == Able{}.leap);
}
