// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"

#include "library/universe/form/cut/cut.h"
#include <map>

/*
	What falls when a cube's carved out (crumble.h): a metre dug out at node (0, 0, 0) of a floor of whole blocks, and
	what's left beside it.
*/

namespace {

using crumble::Kind;

struct Node
{
	Kind kind;
	shape::Shape shape;
};

// Whole blocks under y 0 and at x 2 (a wall), air elsewhere, and what a test puts there.
struct World
{
	std::map<std::tuple<s16, s16, s16>, Node> nodes;

	void put(v3s16 n, Kind kind, shape::Shape shape) { nodes[{ n.X, n.Y, n.Z }] = { kind, shape }; }
	crumble::View view() const
	{
		return {
			.node = [this](v3s16 n) {
				const auto it = nodes.find({ n.X, n.Y, n.Z });
				if (it != nodes.end())
					return it->second.kind;
				return n.Y < 0 || n.X == 2 ? Kind::FIXED : Kind::EMPTY;
			},
			.filled = [this](v3s16 n, v3s16 c) { return nodes.at({ n.X, n.Y, n.Z }).shape.has(c); },
		};
	}
};

// Cells (node sixteenths) from lo to hi filled.
shape::Shape cube(v3s16 lo, v3s16 hi)
{
	shape::Shape s;
	for (s16 y = lo.Y; y <= hi.Y; y++)
		for (s16 z = lo.Z; z <= hi.Z; z++)
			for (s16 x = lo.X; x <= hi.X; x++)
				s.set({ x, y, z }, true);
	return s;
}

const peel::Box HOLE{ { 0, 0, 0 }, { 15, 15, 15 } };
const shape::Shape LIP = cube({ 0, 12, 0 }, { 15, 15, 15 }); // the top quarter of a node, over air

} // namespace

TEST_CASE("crumble: a loose lip over the hole falls; rock's holds, held by the wall beyond")
{
	World soil;
	soil.put({ 1, 0, 0 }, Kind::LOOSE, LIP);
	CHECK(crumble::falls(soil.view(), HOLE).size() == LIP.count());

	World rock;
	rock.put({ 1, 0, 0 }, Kind::CUT, LIP);
	CHECK(crumble::falls(rock.view(), HOLE).empty());
}

TEST_CASE("crumble: loose matter holds what's on it, and lies on a floor")
{
	World under;
	under.put({ 1, 0, 0 }, Kind::LOOSE, LIP);
	under.put({ 1, 1, 0 }, Kind::CUT, cube({ 0, 0, 0 }, { 15, 3, 15 })); // rock resting on it, held by the wall
	CHECK(crumble::falls(under.view(), HOLE).empty());

	World floor;
	floor.put({ 1, 0, 0 }, Kind::LOOSE, cube({ 0, 0, 0 }, { 15, 3, 15 })); // a quarter of soil on the floor
	CHECK(crumble::falls(floor.view(), HOLE).empty());
}

TEST_CASE("crumble: a bit of rock left touching nothing falls; one touching a whole block stays")
{
	World floating;
	floating.put({ 1, 0, 0 }, Kind::CUT, cube({ 0, 8, 0 }, { 3, 11, 3 }));
	CHECK(crumble::falls(floating.view(), HOLE).size() == 64);

	World on;
	on.put({ 1, 0, 0 }, Kind::CUT, cube({ 0, 0, 0 }, { 3, 3, 3 })); // on the floor
	CHECK(crumble::falls(on.view(), HOLE).empty());
}

TEST_CASE("crumble: anything more than a metre counts as held, and so does a loose run taller than one")
{
	World big; // two nodes' worth of cut rock over the hole, one on the other, touching nothing fixed
	big.put({ 0, 1, 0 }, Kind::CUT, cube({ 0, 0, 0 }, { 15, 15, 15 }));
	big.put({ 0, 2, 0 }, Kind::CUT, cube({ 0, 0, 0 }, { 15, 15, 15 }));
	CHECK(crumble::falls(big.view(), HOLE).empty());

	World tall; // two metres of soil over the hole
	tall.put({ 0, 1, 0 }, Kind::LOOSE, cube({ 0, 0, 0 }, { 15, 15, 15 }));
	tall.put({ 0, 2, 0 }, Kind::LOOSE, cube({ 0, 0, 0 }, { 15, 15, 15 }));
	CHECK(crumble::falls(tall.view(), HOLE).empty());
}

TEST_CASE("crumble: what's left touching nothing once a run's fallen falls with it, and so does a piece resting on nothing")
{
	const shape::Shape strip = cube({ 0, 12, 0 }, { 3, 15, 15 }); // a soil lip a quarter wide and deep along the hole
	World beside; // a bit of rock beside the lip (the next node along it), touching nothing else
	beside.put({ 1, 0, 0 }, Kind::LOOSE, strip);
	beside.put({ 1, 0, 1 }, Kind::CUT, cube({ 0, 12, 0 }, { 3, 15, 3 }));
	CHECK(crumble::falls(beside.view(), HOLE).size() == strip.count() + 64);

	World on; // the rock on the lip: the lip holds it, but the two together are held by nothing
	on.put({ 1, 0, 0 }, Kind::LOOSE, strip);
	on.put({ 1, 1, 0 }, Kind::CUT, cube({ 0, 0, 0 }, { 3, 3, 3 }));
	CHECK(crumble::falls(on.view(), HOLE).size() == strip.count() + 64);
}
