// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"

#include "library/universe/worlds/gen/flora/floragen/flora.h"
#include "library/universe/worlds/gen/flora/floragen/genes/presets.h"
#include <stdexcept>
#include <string>

using namespace flora;

/*
	A plant's foot (sprint 173): its stems flare where they stand, and its roots run from the stem down to the
	ground; a world's lineages have neither until the batched TF bump (genes/lineages.cpp: Foot).
*/
class TestFloraFoot : public TestBase {
public:
	TestFloraFoot() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestFloraFoot"; }

	void runTests(IGameDef *gamedef);
	void testRootsMeetTheGround();
	void testFlareThickensTheFoot();
	void testCrownKeptWithRoots();
	void testWorldsHaveFeet();
	void testRootsMeetUnevenGround();
	void testStemsStandDownASlope();
};

static TestFloraFoot g_test_instance;

void TestFloraFoot::runTests(IGameDef *gamedef)
{
	TEST(testRootsMeetTheGround);
	TEST(testFlareThickensTheFoot);
	TEST(testCrownKeptWithRoots);
	TEST(testWorldsHaveFeet);
	TEST(testRootsMeetUnevenGround);
	TEST(testStemsStandDownASlope);
}

namespace {

int presetOf(const std::string &id)
{
	for (int p = 0; p < (int)presets().size(); p++)
		if (id == presets()[p].id)
			return p;
	throw std::out_of_range("no preset " + id);
}

Site jungle()
{
	Site s{};
	s.heat = terragen::ratio(8, 10);
	s.wet = terragen::ratio(8, 10);
	s.light = ONE;
	s.fertility = terragen::ratio(7, 10);
	s.depth = 4;
	return s;
}

bool same(V a, V b)
{
	return a.x == b.x && a.y == b.y && a.z == b.z;
}

Graph grownOf(const Lineage &l, const Ground &ground = Ground{})
{
	const Traits t = traits(l, jungle(), Life());
	if (!t.lives)
		throw std::runtime_error("the test's plant doesn't live in its jungle");
	return grown(t, 5, Parts::Wood, ground).graph;
}

// Ground `reach` columns each way, each column's height (whole blocks) by where it is
template <typename F> Ground groundOf(int32_t reach, F height)
{
	Ground g;
	g.reach = reach;
	g.heights.clear();
	for (int32_t z = -reach; z <= reach; z++)
		for (int32_t x = -reach; x <= reach; x++)
			g.heights.push_back(height(x, z) * 16);
	return g;
}

// The ground's height under a point of a graph, voxels (as the grower reads it: the column it's in)
fix groundUnder(const Graph &g, const Ground &ground, V at)
{
	const auto column = [&](fix v) { return terragen::floorInt(terragen::div(v, terragen::toFix(g.grain)) + terragen::HALF); };
	return terragen::toFix(ground.at(column(at.x), column(at.z))) * g.grain / 16;
}

} // namespace

// Each root leaves the first stem, at a point of it, and its last point's on the ground; as many as the gene says
void TestFloraFoot::testRootsMeetTheGround()
{
	for (uint32_t seed = 1; seed <= 10; seed++) {
		Lineage l = sampled(presetOf("giant"), seed);
		l.genes[(int)Gene::Roots] = terragen::toFix(6);
		l.genes[(int)Gene::RootRise] = seed % 2 ? terragen::ratio(25, 100) : 0; // stilts, and buttresses
		const Graph g = grownOf(l);
		int roots = 0;
		for (const Graph::Axis &a : g.axes) {
			if (a.level != -1)
				continue;
			roots++;
			UASSERT(a.parent == 0 && a.joint >= 0 && a.joint < (int32_t)g.axes[0].points.size());
			UASSERT(same(a.from, g.axes[0].points[a.joint].at));
			UASSERT(!a.points.empty() && a.points.back().at.y == 0);
			for (const Graph::Point &p : a.points)
				UASSERT(p.at.y >= 0 && p.radius > 0);
		}
		UASSERT(roots == 6);
	}
}

// A flared stem is thicker at its foot than the same stem unflared, and the same past the flare
void TestFloraFoot::testFlareThickensTheFoot()
{
	Lineage plain = sampled(presetOf("conifer"), 3);
	plain.genes[(int)Gene::Roots] = 0;
	plain.genes[(int)Gene::Flare] = 0;
	Lineage flared = plain;
	flared.genes[(int)Gene::Flare] = terragen::toFix(2);
	flared.genes[(int)Gene::FlareUp] = terragen::ratio(10, 100);
	const Graph a = grownOf(plain), b = grownOf(flared);
	UASSERT(a.axes[0].points.size() == b.axes[0].points.size());
	UASSERT(b.axes[0].points[0].radius > a.axes[0].points[0].radius * 2);
	const size_t past = b.axes[0].points.size() / 2;
	UASSERT(b.axes[0].points[past].radius == a.axes[0].points[past].radius);
	UASSERT(a.narrows > 0 && a.narrows == b.narrows); // (TF28: every plant narrows to its tips, flared or not)
}

// Roots are grown last and by their own draws: the crown's the same with them or without
void TestFloraFoot::testCrownKeptWithRoots()
{
	Lineage bare = sampled(presetOf("broadleaf"), 7);
	bare.genes[(int)Gene::Roots] = 0;
	Lineage rooted = bare;
	rooted.genes[(int)Gene::Roots] = terragen::toFix(5);
	const Graph a = grownOf(bare), b = grownOf(rooted);
	UASSERT(b.axes.size() == a.axes.size() + 5);
	for (size_t i = 0; i < a.axes.size(); i++)
		UASSERT(a.axes[i].points.size() == b.axes[i].points.size() && same(a.axes[i].from, b.axes[i].from));
	UASSERT(a.leaves.size() == b.leaves.size());
}

// A world's founders draw their foot as the lab does (TF28, sprint 176): some flared, some rooted, not all
void TestFloraFoot::testWorldsHaveFeet()
{
	int flared = 0, rooted = 0;
	const std::vector<Lineage> all = lineages(12345, 1000);
	for (const Lineage &l : all) {
		flared += l.genes[(int)Gene::Flare] > 0;
		rooted += l.genes[(int)Gene::Roots] > 0;
	}
	UASSERT(flared > 0 && flared < (int)all.size());
	UASSERT(rooted > 0 && rooted < (int)all.size());
}

// On a cliff's edge (the ground five blocks down a block from the foot) and a slope, every root ends on the ground
// where it reaches, and nothing's grown into the ground
void TestFloraFoot::testRootsMeetUnevenGround()
{
	const Ground cliff = groundOf(12, [](int32_t, int32_t z) { return z >= 1 ? -5 : 0; });
	const Ground slope = groundOf(12, [](int32_t x, int32_t) { return -x / 2; });
	for (const Ground *ground : { &cliff, &slope })
		for (uint32_t seed = 1; seed <= 6; seed++) {
			Lineage l = sampled(presetOf("broadleaf"), seed);
			l.genes[(int)Gene::Roots] = terragen::toFix(6);
			const Graph g = grownOf(l, *ground);
			int roots = 0;
			for (const Graph::Axis &a : g.axes) {
				if (a.level == -1) {
					roots++;
					UASSERT(a.points.back().at.y == groundUnder(g, *ground, a.points.back().at));
				}
				if (a.level > 0)
					for (const Graph::Point &p : a.points)
						UASSERT(p.at.y >= groundUnder(g, *ground, p.at));
			}
			UASSERT(roots == 6);
		}
}

// On a slope a stem stands on the lowest ground under its foot (down the slope), and grows as much longer
void TestFloraFoot::testStemsStandDownASlope()
{
	Lineage l = sampled(presetOf("broadleaf"), 2);
	l.genes[(int)Gene::Roots] = 0;
	l.genes[(int)Gene::Flare] = terragen::toFix(2);
	const Ground slope = groundOf(12, [](int32_t x, int32_t) { return -x; });
	const Graph flat = grownOf(l), sloped = grownOf(l, slope);
	UASSERT(flat.axes[0].from.y == 0);
	UASSERT(sloped.axes[0].from.y < 0);
	UASSERT(sloped.axes[0].from.y >= -terragen::toFix(2 * sloped.grain)); // (no more than FOOT_DROP)
	UASSERT(sloped.axes[0].points.size() > flat.axes[0].points.size());
}
