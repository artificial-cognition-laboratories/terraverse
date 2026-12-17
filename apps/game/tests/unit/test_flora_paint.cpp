// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"

#include "library/universe/worlds/gen/flora/floragen/derive/paint.h"
#include "library/universe/worlds/gen/flora/floragen/flora.h"

using namespace flora;

/*
	How a plant's faces are painted (sprint 173, derive/paint.h): fine voxels flecked, bark furrowed, its foot
	mossed, its tips young, its twigs lighter than its trunk.
*/
class TestFloraPaint : public TestBase {
public:
	TestFloraPaint() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestFloraPaint"; }

	void runTests(IGameDef *gamedef);
	void testFineVoxelsFlecked();
	void testCornersPainted();
	void testYoungAndThinFromTheGraph();
};

static TestFloraPaint g_test_instance;

void TestFloraPaint::runTests(IGameDef *gamedef)
{
	TEST(testFineVoxelsFlecked);
	TEST(testCornersPainted);
	TEST(testYoungAndThinFromTheGraph);
}

namespace {

mesh::Mesh treeAt(int32_t grain)
{
	const Lineage l = sampled(1, 4); // a broadleaf
	Site site{};
	site.heat = terragen::ratio(5, 10);
	site.wet = terragen::ratio(5, 10);
	const Traits t = traits(l, site, Life());
	if (!t.lives)
		throw std::runtime_error("the test's tree doesn't live at its site");
	mesh::Opts o;
	o.leaves = mesh::Leaves::Voxels;
	o.leaf_grain = grain;
	return mesh::build(grown(t, 1, Parts::Wood).graph, o);
}

float lightOf(uint32_t c)
{
	return ((c >> 16) & 255) + ((c >> 8) & 255) + (c & 255);
}

} // namespace

// At eighths a tree's voxels take every fleck; at halves (a far look) none, so its faces merge as before
void TestFloraPaint::testFineVoxelsFlecked()
{
	int fine[3] = {}, coarse[3] = {};
	for (const mesh::Quad &q : treeAt(8).quads)
		fine[q.fleck]++;
	for (const mesh::Quad &q : treeAt(2).quads)
		coarse[q.fleck]++;
	UASSERT(fine[0] > 0 && fine[1] > 0 && fine[2] > 0);
	UASSERT(coarse[0] == 0 && coarse[2] == 0 && coarse[1] > 0);
}

// A furrow's darker than bark as it is, a ridge lighter; bark's mossed at its foot; a young leaf's lighter
void TestFloraPaint::testCornersPainted()
{
	const uint32_t bark = 0x6a5040, leaf = 0x3a6a30;
	mesh::Quad q;
	q.part = Part::Wood;
	q.corner = { { { 0, 3, 0 }, { 1, 3, 0 }, { 1, 0, 0 }, { 0, 0, 0 } } }; // two corners up the stem, two at its foot
	q.fleck = 1;
	const uint32_t plain = mesh::paint::corner(q, 0, bark);
	q.fleck = 0;
	UASSERT(lightOf(mesh::paint::corner(q, 0, bark)) < lightOf(plain));
	q.fleck = 2;
	UASSERT(lightOf(mesh::paint::corner(q, 0, bark)) > lightOf(plain));
	q.fleck = 1;
	UASSERT(plain == bark); // (up the stem, as it is)
	UASSERT(mesh::paint::corner(q, 3, bark) != bark); // (at its foot, mossed)
	q.part = Part::Leaf;
	q.young = 0;
	const uint32_t old = mesh::paint::corner(q, 0, leaf);
	q.young = 255;
	UASSERT(lightOf(mesh::paint::corner(q, 0, leaf)) > lightOf(old));
}

// Its trunk's the plant's thickest (not thin at all), and some of its leaves are young
void TestFloraPaint::testYoungAndThinFromTheGraph()
{
	int young = 0, trunk = 0, twigs = 0;
	for (const mesh::Quad &q : treeAt(8).quads) {
		young += q.part == Part::Leaf && q.young > 128;
		trunk += q.part == Part::Wood && q.thin == 0;
		twigs += (q.part == Part::Wood || q.part == Part::Branch) && q.thin > 128;
	}
	UASSERT(young > 0 && trunk > 0 && twigs > 0);
}
