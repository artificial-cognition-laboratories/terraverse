// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"

#include "library/universe/worlds/gen/flora/floragen/floragen.h"

using namespace flora;

/*
	How a plant's faces are painted (sprint 173, derive/paint.h): fine voxels flecked, bark furrowed, its foot
	mossed, its tips young, its twigs lighter than its trunk.
*/

namespace {

mesh::Mesh treeAt(int32_t grain);
float lightOf(uint32_t c);

} // namespace

// At eighths a tree's voxels take every fleck; at halves (a far look) none, so its faces merge as before
TEST_CASE("FloraPaint: fine voxels are flecked, coarse ones merge")
{
	int fine[3] = {}, coarse[3] = {};
	for (const mesh::Quad &q : treeAt(8).quads)
		fine[q.fleck]++;
	for (const mesh::Quad &q : treeAt(2).quads)
		coarse[q.fleck]++;
	CHECK((fine[0] > 0 && fine[1] > 0 && fine[2] > 0));
	CHECK((coarse[0] == 0 && coarse[2] == 0 && coarse[1] > 0));
}

// A furrow's darker than bark as it is, a ridge lighter; bark's mossed at its foot; a young leaf's lighter
TEST_CASE("FloraPaint: furrows are darker, ridges lighter, the foot mossed and young leaves lighter")
{
	const uint32_t bark = 0x6a5040, leaf = 0x3a6a30;
	mesh::Quad q;
	q.part = Part::Wood;
	q.corner = { { { 0, 3, 0 }, { 1, 3, 0 }, { 1, 0, 0 }, { 0, 0, 0 } } }; // two corners up the stem, two at its foot
	q.fleck = 1;
	const uint32_t plain = mesh::paint::corner(q, 0, bark);
	q.fleck = 0;
	CHECK(lightOf(mesh::paint::corner(q, 0, bark)) < lightOf(plain));
	q.fleck = 2;
	CHECK(lightOf(mesh::paint::corner(q, 0, bark)) > lightOf(plain));
	q.fleck = 1;
	CHECK(plain == bark); // (up the stem, as it is)
	CHECK(mesh::paint::corner(q, 3, bark) != bark); // (at its foot, mossed)
	q.part = Part::Leaf;
	q.young = 0;
	const uint32_t old = mesh::paint::corner(q, 0, leaf);
	q.young = 255;
	CHECK(lightOf(mesh::paint::corner(q, 0, leaf)) > lightOf(old));
}

// Its trunk's the plant's thickest (not thin at all), and some of its leaves are young
TEST_CASE("FloraPaint: the trunk is thickest and young leaves and thin twigs come from the graph")
{
	int young = 0, trunk = 0, twigs = 0;
	for (const mesh::Quad &q : treeAt(8).quads) {
		young += q.part == Part::Leaf && q.young > 128;
		trunk += q.part == Part::Wood && q.thin == 0;
		twigs += (q.part == Part::Wood || q.part == Part::Branch) && q.thin > 128;
	}
	CHECK((young > 0 && trunk > 0 && twigs > 0));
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
