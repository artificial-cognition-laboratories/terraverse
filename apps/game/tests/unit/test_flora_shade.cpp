// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"

#include "library/universe/worlds/gen/flora/floragen/derive/shade.h"
#include "library/universe/worlds/gen/flora/floragen/derive/shell.h"

/*
	A plant's own shade (flora::mesh::shade, sprints 159, 160): a crown is lit
	on its top and dark under it, its sides darker the lower they are; a low
	plant's shaded less.
*/
class TestFloraShade : public TestBase {
public:
	TestFloraShade() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestFloraShade"; }

	void runTests(IGameDef *gamedef);

	void testCrownLitOnTopDarkUnder();
	void testLowPlantsLighter();
};

static TestFloraShade g_test_instance;

void TestFloraShade::runTests(IGameDef *gamedef)
{
	TEST(testCrownLitOnTopDarkUnder);
	TEST(testLowPlantsLighter);
}

namespace {

using flora::mesh::Quad;

// A cube of leaves `blocks` a side at 4 cells a block, its faces shaded
std::vector<Quad> shadedCube(int32_t blocks)
{
	using namespace flora::mesh;
	constexpr int32_t GRAIN = 4;
	const int32_t side = blocks * GRAIN;
	CellMap<flora::Part> cells;
	CellMap<int32_t> riding;
	for (int32_t z = 0; z < side; z++)
		for (int32_t y = 0; y < side; y++)
			for (int32_t x = 0; x < side; x++) {
				cells.try_emplace({ x, y, z }, flora::Part::Leaf);
				riding.try_emplace({ x, y, z }, -1);
			}
	const float size = 1.f / GRAIN;
	const std::array<float, 3> origin{ 0, 0, 0 };
	std::vector<Quad> quads = shell::faces({ /*cells*/ cells, /*riding*/ riding, /*size*/ size, /*origin*/ origin },
			shell::Fill::Inside);
	shade::apply(quads, { /*cells*/ cells, /*size*/ size, /*origin*/ origin });
	return quads;
}

// The darkest corner facing down
float underOf(const std::vector<Quad> &quads)
{
	float under = 1;
	for (const Quad &q : quads)
		if (q.normal[1] < -0.5f)
			for (float s : q.shade)
				under = std::min(under, s);
	return under;
}

} // namespace

// A crown three blocks a side: its top's corners open, its underside's the darkest, each side brighter at its top than
// its foot
void TestFloraShade::testCrownLitOnTopDarkUnder()
{
	const std::vector<Quad> quads = shadedCube(3);
	float top = 1, side_top = 0, side_foot = 1;
	for (const Quad &q : quads)
		for (int k = 0; k < 4; k++) {
			if (q.normal[1] > 0.5f)
				top = std::min(top, q.shade[k]);
			else if (q.normal[1] < -0.5f)
				continue;
			else if (q.corner[k][1] > 2.9f)
				side_top = std::max(side_top, q.shade[k]);
			else if (q.corner[k][1] < 0.1f)
				side_foot = std::min(side_foot, q.shade[k]);
		}
	const float under = underOf(quads);
	UASSERTEQ(float, top, 1.f);
	UASSERT(under < 0.4f); // two blocks of leaves over it: e^(−2.4), held at the darkest (0.35)
	UASSERT(side_top > 0.9f);
	UASSERT(side_foot < side_top - 0.3f);
	UASSERT(under <= side_foot);
}

// A plant lower than a crown is shaded less: one a block tall, its underside well lit
void TestFloraShade::testLowPlantsLighter()
{
	const float low = underOf(shadedCube(1)), crown = underOf(shadedCube(3));
	UASSERT(low > 0.7f);
	UASSERT(low > crown + 0.3f);
}
