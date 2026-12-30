// Terraverse: boxes and solids, read into what they are to a body.
#include "library/universe/entities/navigate/navigate.h"
#include "library/vendors/doctest/doctest.h"

using namespace navigate;

namespace {
aabb3f box(v3f a, v3f b) { return aabb3f(a - v3f(0.5f), b - v3f(0.5f)); } // 0..1 in node (0, 0, 0)
Cell read(const std::vector<aabb3f> &boxes, u8 is = 0)
{
	Reader r;
	r.node(0, 0, 0, 7, is, true);
	for (const aabb3f &b : boxes)
		r.box(b);
	return r.done().cells[0];
}
}

TEST_CASE("a node that stops a body and has no box was left out as buried: it's whole")
{
	const Cell c = read({});
	CHECK(c.top == 16);
	CHECK(c.what == 7);
	CHECK(c.known());
	Reader open;
	CHECK(open.done().cells[0].top == 0);
}

TEST_CASE("a slab stands at its half, a fence over its node, a hung one from its underside")
{
	CHECK(read({ box({ 0, 0, 0 }, { 1, 0.5f, 1 }) }).top == 8);
	CHECK(read({ box({ 0.375f, 0, 0.375f }, { 0.625f, 1.5f, 0.625f }) }).top == 24);
	const Cell hung = read({ box({ 0, 0.5f, 0 }, { 1, 1, 1 }) });
	CHECK(hung.from == 8);
	CHECK(hung.top == 16);
}

TEST_CASE("a stair is walked up its front and is a wall at its back")
{
	const Cell c = read({ box({ 0, 0, 0 }, { 1, 0.5f, 1 }), box({ 0.5f, 0.5f, 0 }, { 1, 1, 1 }) });
	CHECK(c.top == 8);
	CHECK(c.sides[0] == 8);
	CHECK(c.sides[1] == 16);
}

TEST_CASE("a door's leaf is in the way on its own side alone; a trapdoor lying flat isn't a door")
{
	const Cell c = read({ box({ 0, 0, 0 }, { 1, 1, 0.1875f }) }, Cell::DOOR);
	CHECK(c.top == 0);
	CHECK(c.sides[2] == 16);
	CHECK(c.sides[3] == 0);
	CHECK(c.has(Cell::DOOR));
	CHECK_FALSE(read({ box({ 0, 0, 0 }, { 1, 0.1875f, 1 }) }, Cell::DOOR).has(Cell::DOOR));
}

TEST_CASE("a slope is a height at each side")
{
	Reader r;
	r.node(0, 0, 0, 7, 0, true);
	// up from nothing at −x to a whole node at +x: two wedges, as the ground's field is given
	const auto at = [](float x, float h, float z) { return v3f(x - 0.5f, h - 0.5f, z - 0.5f); };
	r.hull({ 0, 0, 0 }, { at(0, 0, 0), at(1, 0, 0), at(1, 1, 0), at(1, 0, 1), at(1, 1, 1) });
	r.hull({ 0, 0, 0 }, { at(0, 0, 0), at(1, 0, 1), at(1, 1, 1), at(0, 0, 1) });
	const Cell c = r.done().cells[0];
	CHECK(c.sides[0] <= 2);
	CHECK(c.sides[1] >= 14);
	CHECK(c.top >= 5);
	CHECK(c.top <= 11);
}
