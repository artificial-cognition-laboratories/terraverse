// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"

#include "library/universe/worlds/gen/flora/floragen/flora.h"
#include "library/universe/worlds/gen/flora/floragen/fruit/fruit.h"
#include "library/universe/worlds/gen/flora/floragen/derive/fruits.h"
#include "src/shared/game/picked/picked.h"
#include <stdexcept>

using namespace flora;

/*
	A plant's fruit (sprint 173): its form laid as voxels (fruit/fruit.h), borne where its genes say (grow.cpp:
	borne()), and drawn blushed (derive/fruits.h); picked one at a time (sprint 178: each its box, drawn without it,
	kept as picked::text).
*/
class TestFloraFruit : public TestBase {
public:
	TestFloraFruit() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestFloraFruit"; }

	void runTests(IGameDef *gamedef);
	void testFormsShapeIt();
	void testBorneWhereItSays();
	void testDrawnBlushed();
	void testPickedOneAtATime();
	void testPickedKept();
};

static TestFloraFruit g_test_instance;

void TestFloraFruit::runTests(IGameDef *gamedef)
{
	TEST(testFormsShapeIt);
	TEST(testBorneWhereItSays);
	TEST(testDrawnBlushed);
	TEST(testPickedOneAtATime);
	TEST(testPickedKept);
}

namespace {

// A fruit's cells' extent each way (of its Part::Fruit cells), and how many of each part
struct Extent
{
	std::array<int32_t, 3> lo{ INT32_MAX, INT32_MAX, INT32_MAX }, hi{ INT32_MIN, INT32_MIN, INT32_MIN };
	int fruit = 0, leaf = 0, blushed = 0;
	int32_t across(int k) const { return hi[k] - lo[k] + 1; }
};

Extent extentOf(const std::vector<fruit::Cell> &cells)
{
	Extent e;
	for (const fruit::Cell &c : cells) {
		if (c.part == Part::Leaf)
			e.leaf++;
		if (c.part != Part::Fruit)
			continue;
		e.fruit++;
		e.blushed += c.blush > 0;
		for (int k = 0; k < 3; k++) {
			e.lo[k] = std::min(e.lo[k], c.at[k]);
			e.hi[k] = std::max(e.hi[k], c.at[k]);
		}
	}
	return e;
}

Graph::Fruit round()
{
	Graph::Fruit f{};
	f.size = terragen::toFix(1);
	f.hang = -terragen::ONE;
	return f;
}

Graph grownBearing(int32_t bear)
{
	int broadleaf = -1;
	for (size_t p = 0; p < presets().size(); p++)
		if (std::string(presets()[p].id) == "broadleaf")
			broadleaf = (int)p;
	Lineage l = sampled(broadleaf, 3);
	l.genes[(int)Gene::Fruit] = terragen::ratio(9, 10);
	l.genes[(int)Gene::Bear] = terragen::toFix(bear);
	Site site{};
	site.heat = terragen::ratio(5, 10);
	site.wet = terragen::ratio(5, 10);
	const Traits t = traits(l, site, Life());
	if (!t.lives || t.leafing <= 0)
		throw std::runtime_error("the test's tree isn't in leaf at its site");
	return grown(t, 2, Parts::Wood).graph;
}

} // namespace

// Long is long, flat is flat, a bunch is many, a cap is leaves, a blush is toward its end, and a tiny one still reads
// (its least in sixteenths, whatever the grain)
void TestFloraFruit::testFormsShapeIt()
{
	const Extent ball = extentOf(fruit::cells(round(), 8, 16));
	UASSERT(ball.fruit > 0 && ball.leaf == 0 && ball.blushed == 0);
	UASSERT(std::abs(ball.across(1) - ball.across(0)) <= 1); // (as long as it's wide)

	Graph::Fruit f = round();
	f.length = terragen::toFix(3);
	const Extent long_ = extentOf(fruit::cells(f, 8, 16));
	UASSERT(long_.across(1) >= 2 * long_.across(0));

	f = round();
	f.flat = terragen::ratio(8, 10);
	const Extent flat = extentOf(fruit::cells(f, 8, 16));
	UASSERT(flat.across(2) < flat.across(0));

	f = round();
	f.bunch = 8;
	UASSERT(extentOf(fruit::cells(f, 6, 16)).fruit > 4 * extentOf(fruit::cells(round(), 6, 16)).fruit);

	f = round();
	f.cap = terragen::ONE;
	f.blush = terragen::HALF;
	const std::vector<fruit::Cell> capped = fruit::cells(f, 8, 16);
	const Extent e = extentOf(capped);
	UASSERT(e.leaf > 0 && e.blushed > 0 && e.blushed < e.fruit);
	for (const fruit::Cell &c : capped) // (hanging: its end's below, so only its lower half's blushed)
		if (c.part == Part::Fruit && c.blush > 0)
			UASSERT(c.at[1] < (e.lo[1] + e.hi[1]) / 2 + 1);

	UASSERT(extentOf(fruit::cells(round(), 0.1f, 16)).across(1) >= (int32_t)fruit::LEAST);
	UASSERT(extentOf(fruit::cells(round(), 0.1f, 4)).across(1) <= 2); // (coarser, the least is as many sixteenths)
}

// At its tips, along its twigs, or on its old wood out on the bark; and its crown the same wherever it bears
void TestFloraFruit::testBorneWhereItSays()
{
	const Graph tips = grownBearing(0), twigs = grownBearing(1), old = grownBearing(2);
	int32_t last = 0;
	for (const Graph::Axis &a : tips.axes)
		last = std::max(last, a.level);
	UASSERT(last > 0);
	for (const Graph *g : { &twigs, &old }) {
		UASSERT(g->axes.size() == tips.axes.size());
		for (size_t i = 0; i < tips.axes.size(); i++)
			UASSERT(g->axes[i].points.size() == tips.axes[i].points.size() && g->axes[i].from.y == tips.axes[i].from.y);
	}
	UASSERT(!tips.fruits.empty() && !twigs.fruits.empty() && !old.fruits.empty());
	for (const Graph::Bud &b : tips.fruits)
		UASSERT(b.point == -1);
	for (const Graph::Bud &b : twigs.fruits)
		UASSERT(b.point >= 0 && twigs.axes[(size_t)b.axis].level == last);
	for (const Graph::Bud &b : old.fruits) {
		const Graph::Axis &a = old.axes[(size_t)b.axis];
		UASSERT(b.point >= 0 && a.level < last);
		UASSERT(b.at.x != a.points[(size_t)b.point].at.x || b.at.z != a.points[(size_t)b.point].at.z);
	}
}

// Drawn, its fruit's faces are there, and a blushed one's carry their blush
void TestFloraFruit::testDrawnBlushed()
{
	Graph g = grownBearing(0);
	g.fruit.blush = terragen::ONE;
	g.fruit.size = terragen::toFix(4) * g.grain / 16 * 16; // (a big one: a quarter block)
	const mesh::Mesh m = mesh::build(g, mesh::Opts{});
	int fruit = 0, blushed = 0;
	for (const mesh::Quad &q : m.quads)
		if (q.part == Part::Fruit) {
			fruit++;
			blushed += q.young > 0;
		}
	UASSERT(fruit > 0 && blushed > 0 && blushed < fruit);
}

// Each fruit has a box round where it hangs, and drawn with one picked, the plant has the rest: that one's quads fewer,
// at the grain the game draws (the world's voxels), and none of its cells inside its box
void TestFloraFruit::testPickedOneAtATime()
{
	Graph g = grownBearing(0);
	UASSERT(g.fruits.size() >= 2);
	const bones::Finder find(g);
	const std::vector<mesh::fruits::Box> boxes = mesh::fruits::boxes(g, find, 16);
	UASSERT(boxes.size() == g.fruits.size());
	for (const mesh::fruits::Box &b : boxes)
		for (int k = 0; k < 3; k++)
			UASSERT(b.least[k] < b.most[k]);
	mesh::Opts opts;
	opts.leaves = mesh::Leaves::Voxels;
	opts.leaf_grain = 16;
	const auto fruitCells = [&](const std::vector<bool> &picked) {
		size_t n = 0;
		opts.picked = picked;
		for (const mesh::Quad &q : mesh::build(g, opts).quads)
			n += q.part == Part::Fruit;
		return n;
	};
	const size_t all = fruitCells({}), but_one = fruitCells({ true }), none = fruitCells(std::vector<bool>(g.fruits.size(), true));
	UASSERT(all > but_one && but_one > none && none == 0);
	// (what's past the list's end is still there)
	UASSERTEQ(size_t, fruitCells({ false, false }), all);
}

// What's picked is kept as text and read back the same, trailing unpicked left off; what isn't hex is refused
void TestFloraFruit::testPickedKept()
{
	UASSERTEQ(std::string, picked::text({}), "");
	UASSERTEQ(std::string, picked::text({ false, false }), "");
	const std::vector<bool> some{ true, false, false, true, false, true };
	UASSERTEQ(std::string, picked::text(some), "92");
	std::vector<bool> back = picked::read(picked::text(some));
	back.resize(some.size());
	UASSERT(back == some);
	bool refused = false;
	try {
		picked::read("9z");
	} catch (const std::invalid_argument &) {
		refused = true;
	}
	UASSERT(refused);
}
