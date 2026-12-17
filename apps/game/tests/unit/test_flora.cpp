// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"

#include "src/shared/base/exceptions.h"
#include "library/universe/worlds/gen/flora/floragen/flora.h"
#include "library/universe/worlds/gen/flora/floragen/genes/presets.h"
#include "src/shared/map/block/mapblock.h"
#include "src/shared/base/serialization.h"
#include "library/universe/worlds/sim/flora/sprig/sprig.h"
#include "library/universe/worlds/sim/flora/sward/sward.h"
#include <map>
#include <set>
#include <algorithm>
#include <cstring>
#include <cmath>
#include <sstream>
#include <chrono>

using namespace flora;
using terragen::ratio;

/*
	Flora (the flora folder): every plant is one generator's answer to its
	genes, bent by its site. The same seed grows the same plant; a kinder
	site grows a bigger one; a lineage dies outside what it bears, and says
	of what; each kind of plant keeps its place; and what the genes say
	shows in what grows.
*/
class TestFlora : public TestBase {
public:
	TestFlora() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestFlora"; }

	void runTests(IGameDef *gamedef);

	void testSamePlantFromSameSeed();
	void testSampledStayInTheirPreset();
	void testKinderSitesGrowMore();
	void testPlacesKeepTheirPlants();
	void testEveryPresetGrows();
	void testGenesShow();
	void testWorldsDiffer();
	void testNothingReachesTooFar();
	void testIdsKeepTheirPlants();
	void testMeshesFromGraphs();
	void testVoxelsAreTheWorlds();
	void testCoarserIsNoLarger();
	void testBodiesBendPlants();
	void testLeavesBendWhereTouched();
	void testWoodsAreCommunities();
	void testContinentsDiffer();
	void testLinesDescend();
	void testSprigsKept(IGameDef *gamedef);
	void testGrassesAreSwards();
	void testClimatesChooseGrasses();
	void testSwardsKept(IGameDef *gamedef);
	void testTuftsFromGenes();
};

static TestFlora g_test_instance;

void TestFlora::runTests(IGameDef *gamedef)
{
	TEST(testSamePlantFromSameSeed);
	TEST(testSampledStayInTheirPreset);
	TEST(testWoodsAreCommunities);
	TEST(testContinentsDiffer);
	TEST(testLinesDescend);
	TEST(testKinderSitesGrowMore);
	TEST(testPlacesKeepTheirPlants);
	TEST(testEveryPresetGrows);
	TEST(testGenesShow);
	TEST(testWorldsDiffer);
	TEST(testNothingReachesTooFar);
	TEST(testIdsKeepTheirPlants);
	TEST(testMeshesFromGraphs);
	TEST(testVoxelsAreTheWorlds);
	TEST(testCoarserIsNoLarger);
	TEST(testBodiesBendPlants);
	TEST(testLeavesBendWhereTouched);
	TEST(testSprigsKept, gamedef);
	TEST(testGrassesAreSwards);
	TEST(testClimatesChooseGrasses);
	TEST(testSwardsKept, gamedef);
	TEST(testTuftsFromGenes);
}

static const uint32_t WORLD = 0x7e22a;
// testSamePlantFromSameSeed (TF26: fruit, sprint 140; sprint 173: the fruit drawn as its form, a round one on a
// stalk, not a box: only its look, where it bears and what it gives unchanged; TF28, sprint 176: founders draw
// every gene, the foot's and fruit's forms too, and every plant narrows to its tips)
static const uint32_t GOLDEN = 739846585u;

// the tests' species: the starter set's founders, as many as a world of the game holds (sprint 176)
static const Table &species()
{
	static const Table table = tableOf(lineages(STARTER_SEED, STARTER_COUNT), "test");
	return table;
}

static Site site(int heat, int wet, int season = 0, int depth = 4)
{
	Site s;
	s.heat = ratio(heat, 100);
	s.wet = ratio(wet, 100);
	s.season = ratio(season, 100);
	s.depth = depth;
	return s;
}

static const Site TEMPERATE = site(5, 25), TAIGA = site(-35, 20), JUNGLE = site(70, 75), DESERT = site(70, -70);

static Lineage of(const char *preset)
{
	for (const Lineage &l : lineages(WORLD, (int)presets().size()))
		if (!strcmp(presets()[l.preset].id, preset))
			return l;
	throw BaseException(std::string("no preset ") + preset);
}

static uint32_t fingerprint(const Plant &p)
{
	uint32_t h = 2166136261u;
	for (const Voxel &v : p.voxels)
		for (const int32_t part : { (int32_t)v.x, (int32_t)v.y, (int32_t)v.z, (int32_t)v.part, (int32_t)v.size })
			h = (h ^ (uint32_t)part) * 16777619u;
	return h;
}

static fix height(const Lineage &l, const Site &s) { return traits(l, s).gene(Gene::Height); }

void TestFlora::testSamePlantFromSameSeed()
{
	const Traits t = traits(of("broadleaf"), TEMPERATE);
	const Plant one = grow(t, 7), again = grow(t, 7), other = grow(t, 8);
	UASSERT(!one.voxels.empty());
	UASSERTEQ(uint32_t, fingerprint(one), fingerprint(again));
	UASSERT(fingerprint(one) != fingerprint(other));
	// (pinned: the generator will plant these, and a world code must keep its plants)
	UASSERTEQ(uint32_t, fingerprint(one), GOLDEN);
}

// A preset sampled (the floragen lab's start) is the same for the same seed, and every gene the preset ranges stays in
// its range: never blended, never strayed (its fruit aside, which the kinds that bear draw for themselves)
void TestFlora::testSampledStayInTheirPreset()
{
	const Gene FRUITS[] = { Gene::Fruit, Gene::Berry, Gene::Hang };
	for (int p = 0; p < (int)preset::rows().size(); p++)
		for (uint32_t seed = 1; seed <= 40; seed++) {
			const Lineage l = sampled(p, seed);
			UASSERT(l.preset == p);
			UASSERT(l.genes == sampled(p, seed).genes);
			for (const preset::Range &r : preset::rows()[p].genes) {
				if (std::find(std::begin(FRUITS), std::end(FRUITS), r.gene) != std::end(FRUITS))
					continue;
				const fix v = l.genes[(int)r.gene], slack = GENES[(int)r.gene].whole ? terragen::HALF : 0;
				UASSERT(v >= r.lo - slack && v <= r.hi + slack);
			}
		}
	UASSERT(sampled(0, 1).genes != sampled(0, 2).genes);
	EXCEPTION_CHECK(std::out_of_range, sampled((int)preset::rows().size(), 1));
}

void TestFlora::testKinderSitesGrowMore()
{
	const Lineage oak = of("broadleaf");
	UASSERT(height(oak, JUNGLE) > height(oak, TEMPERATE));
	UASSERT(strategy(TAIGA).limit == Limit::Cold);
	UASSERT(strategy(DESERT).limit == Limit::Drought);
	Site rock = TEMPERATE, gale = TEMPERATE, oasis = DESERT;
	rock.depth = 0;
	gale.wind = terragen::ONE;
	oasis.bank = true;
	UASSERT(height(oak, rock) < height(oak, TEMPERATE));
	UASSERT(height(oak, gale) < height(oak, TEMPERATE));
	UASSERT(traits(oak, oasis).lives);
	// shade grows bigger leaves
	Site shade = JUNGLE;
	shade.light = ratio(15, 100);
	const Lineage leaf = of("monstera");
	UASSERT(traits(leaf, shade).gene(Gene::Size) > traits(leaf, JUNGLE).gene(Gene::Size));
}

void TestFlora::testPlacesKeepTheirPlants()
{
	Site floor = JUNGLE, marsh = site(5, -10);
	floor.light = ratio(15, 100);
	marsh.bank = true;
	UASSERT(traits(of("giant"), TAIGA).why == Limit::Cold);
	UASSERT(traits(of("weeping"), DESERT).why == Limit::Drought);
	UASSERT(traits(of("fern"), floor).lives);
	UASSERT(traits(of("monstera"), floor).lives);
	UASSERT(traits(of("grass"), floor).why == Limit::Shade);
	UASSERT(traits(of("cactus"), DESERT).lives);
	UASSERT(traits(of("agave"), DESERT).lives);
	UASSERT(traits(of("cactus"), JUNGLE).why == Limit::Wet);
	UASSERT(!traits(of("reed"), site(5, -10)).lives);
	UASSERT(traits(of("reed"), marsh).lives);
	UASSERT(traits(of("palm"), TAIGA).why == Limit::Cold);
	UASSERT(grow(traits(of("weeping"), DESERT), 1).voxels.empty());
}

void TestFlora::testEveryPresetGrows()
{
	// each where it does best of a few places, standing on the ground
	const Site places[] = { TEMPERATE, TAIGA, JUNGLE, DESERT, site(60, -15, 70) };
	for (const Lineage &l : lineages(WORLD, (int)presets().size())) {
		if (presets()[l.preset].group == std::string("Grasses"))
			continue; // (a sward's: tufts, not a plant grown at a column; testTuftsFromGenes)
		const Site *home = nullptr;
		fix best = -1;
		for (const Site &s : places)
			if (traits(l, s).lives && height(l, s) > best) {
				best = height(l, s);
				home = &s;
			}
		UASSERT(home);
		const Plant p = grow(traits(l, *home), l.seed);
		UASSERT(p.voxels.size() > 20);
		bool footed = false;
		for (const Voxel &v : p.voxels) {
			UASSERT(v.y >= 0);
			footed = footed || v.y <= 1;
		}
		UASSERT(footed);
	}
}

void TestFlora::testGenesShow()
{
	Site floor = JUNGLE;
	floor.light = ratio(30, 100);
	Life spring;
	spring.season = ratio(25, 100);
	const Plant cactus = grow(traits(of("cactus"), DESERT, spring), 1), monstera = grow(traits(of("monstera"), floor), 1),
			oak = grow(traits(of("broadleaf"), TEMPERATE), 1), grass = grow(traits(of("grass"), TEMPERATE), 1);
	const auto n = [](const Plant &p, Part part) { return p.count[(int)part]; };
	// a cactus is flesh and flowers, no leaves; an oak is wood and leaves
	UASSERT(n(cactus, Part::Flesh) > 0 && n(cactus, Part::Flower) > 0 && n(cactus, Part::Leaf) == 0);
	UASSERT(n(oak, Part::Wood) > 0 && n(oak, Part::Leaf) > 100);
	UASSERT(n(grass, Part::Wood) == 0 && n(grass, Part::Leaf) > 0);
	// small plants are grown fine, big ones coarser
	UASSERTEQ(int, monstera.grain, 16);
	UASSERT(oak.grain < monstera.grain);
	// a split leaf has fewer voxels than the same leaf whole
	Traits whole = traits(of("monstera"), floor);
	whole.genes[(int)Gene::Splits] = 0;
	whole.genes[(int)Gene::Holes] = 0;
	UASSERT(n(grow(whole, 1), Part::Leaf) > n(monstera, Part::Leaf));
}

void TestFlora::testWorldsDiffer()
{
	// the same preset in two worlds: different genes, different names
	const std::vector<Lineage> a = lineages(1, (int)presets().size()), b = lineages(2, (int)presets().size());
	int same = 0;
	for (size_t i = 0; i < a.size(); i++) {
		UASSERT(a[i].preset == b[i].preset);
		same += a[i].genes == b[i].genes;
	}
	UASSERTEQ(int, same, 0);
	UASSERT(a[0].name != b[0].name);
}

void TestFlora::testNothingReachesTooFar()
{
	// the generator grows plants this far into a chunk from its neighbours: past it, they'd be cut at the seam
	const Site places[] = { TEMPERATE, TAIGA, JUNGLE, DESERT, site(90, 90), site(60, -15, 70) };
	// (each preset's founders, and a sample of the lines descended from them: they grow past their kind's ranges)
	std::vector<Lineage> sample;
	for (uint32_t world = 1; world <= 8; world++) {
		const std::vector<Lineage> all = lineages(world, 1200);
		for (size_t i = 0; i < all.size(); i += i < 2 * presets().size() ? 1 : 23)
			sample.push_back(all[i]);
	}
	for (const Lineage &l : sample)
		for (const Site &s : places) {
			const Traits t = traits(l, s);
			if (!t.lives)
				continue;
			const Plant p = grow(t, l.seed);
			const int32_t reach = (p.reach + p.grain - 1) / p.grain + 1;
			UASSERT(reach <= MOST_REACH);
			// (a small plant: under a tree's height)
			UASSERT(l.genes[(int)Gene::Height] >= terragen::toFix(3) || reach <= MOST_GROUND_REACH);
		}
}

void TestFlora::testIdsKeepTheirPlants()
{
	// a plant's id is all of it: round its site and it's the same id, the same plant
	Forest forest(WORLD, species());
	for (const Site &s : { TEMPERATE, TAIGA, JUNGLE, DESERT }) {
		for (int lineage = 0; lineage < (int)forest.all().size(); lineage += 7) {
			const uint32_t id = Forest::idOf(lineage, s, 12345);
			UASSERTEQ(int, Forest::lineageOf(id), lineage);
			UASSERTEQ(uint32_t, Forest::idOf(lineage, Forest::siteOf(id), 12345), id);
		}
	}
	// grown from the rounded site, whatever site first asked
	Site near = TEMPERATE;
	near.heat += ratio(1, 100);
	const int oak = 0;
	UASSERTEQ(uint32_t, Forest::idOf(oak, near, 3), Forest::idOf(oak, TEMPERATE, 3));
	Forest other(WORLD, species());
	other.grown(Forest::idOf(oak, near, 3));
	UASSERTEQ(uint32_t, fingerprint(flora::voxels(forest.grown(Forest::idOf(oak, TEMPERATE, 3))->graph)),
			fingerprint(flora::voxels(other.grown(Forest::idOf(oak, TEMPERATE, 3))->graph)));
}

// A block's small plants survive the disk and the network; one from before (31) has none.
void TestFlora::testSprigsKept(IGameDef *gamedef)
{
	const sprig::Sprig s{ 0xdeadbeef, Forest::idOf(3, JUNGLE, 5), 6 };
	for (bool disk : { true, false }) {
		MapBlock block({}, gamedef);
		block.setNodeNoCheck({ 2, 3, 4 }, MapNode(CONTENT_AIR));
		block.m_sprigs.set({ 2, 3, 4 }, s);
		std::stringstream ss(std::ios::binary | std::ios::in | std::ios::out);
		block.serialize(ss, SER_FMT_VER_HIGHEST_WRITE, disk, -1);
		MapBlock back({}, gamedef);
		back.deSerialize(ss, SER_FMT_VER_HIGHEST_WRITE, disk);
		const sprig::Sprig *got = back.m_sprigs.get({ 2, 3, 4 });
		UASSERT(got && *got == s);
		UASSERT(!back.m_sprigs.get({ 2, 3, 5 }));
	}
	MapBlock block({}, gamedef);
	block.m_sprigs.set({ 1, 1, 1 }, s);
	std::stringstream ss(std::ios::binary | std::ios::in | std::ios::out);
	block.serialize(ss, 31, true, -1);
	MapBlock back({}, gamedef);
	back.deSerialize(ss, 31, true);
	UASSERT(back.m_sprigs.empty());
}

// Every plant with a graph has a mesh: about its budget (a template's leaf can overshoot it at
// the coarsest), its corners finite and near its foot, and a leaf grain asked for is the one used.
void TestFlora::testMeshesFromGraphs()
{
	for (const Lineage &l : lineages(WORLD, (int)presets().size())) {
		const Traits t = traits(l, presets()[l.preset].group == std::string("Succulents") ? DESERT : JUNGLE);
		if (!t.lives || t.cover.on)
			continue;
		const Grown g = grown(t, l.seed);
		UASSERT(!g.graph.axes.empty());
		const mesh::Mesh m = mesh::build(g.graph, {});
		UASSERT(!m.quads.empty());
		UASSERT(m.quads.size() <= mesh::Opts().budget || m.leaf_grain == 1);
		const float most = (float)(MOST_REACH + 64);
		for (const mesh::Quad &q : m.quads)
			for (const auto &c : q.corner)
				for (const float v : c)
					UASSERT(std::isfinite(v) && std::fabs(v) < most);
		// a tree's wood is the map's: within the reach the generator looks, and its crown at a game's budget
		UASSERT(g.reach <= MOST_REACH);
		if (t.gene(Gene::Height) >= terragen::toFix(3) && t.gene(Gene::Woody) >= HALF)
			UASSERT(!g.wood.empty());
		mesh::Opts game;
		game.budget = 12000;
		game.wood = mesh::Wood::Thin;
		game.leaves = mesh::Leaves::Merged;
		const mesh::Mesh crown = mesh::build(g.graph, game);
		UASSERT(crown.quads.size() <= game.budget || crown.leaf_grain == 1);
		mesh::Opts coarse;
		coarse.leaf_grain = 2;
		if (!g.graph.leaves.empty())
			UASSERTEQ(int, mesh::build(g.graph, coarse).leaf_grain, 2);
	}
}

// A body walked through a plant bends what's thin enough to bend (never a solid bone), and once it's
// gone the plant sways back to rest; nothing it does is ever not a number.
void TestFlora::testBodiesBendPlants()
{
	for (const char *preset : { "shrub", "grass", "herb", "broadleaf" }) {
		const Grown g = grown(traits(of(preset), TEMPERATE), 1);
		const std::vector<bones::Bone> all = bones::of(g.graph);
		UASSERT(!all.empty());
		bend::Bend b(all);
		float most = 0;
		for (int f = 0; f < 120; f++) {
			const float x = -2 + f * 4.f / 120;
			b.step(1 / 60.f, { { { x, 0.35f, 0.1f }, { x, 1.35f, 0.1f }, 0.35f } });
			for (size_t i = 0; i < all.size(); i++) {
				const bones::F3 tip = b.poses()[i].point(all[i].tip);
				for (const float v : tip)
					UASSERT(std::isfinite(v));
				const float moved = std::hypot(tip[0] - all[i].tip[0], tip[1] - all[i].tip[1], tip[2] - all[i].tip[2]);
				if (all[i].solid)
					UASSERT(moved < 1e-3f || all[i].parent >= 0);
				most = std::max(most, moved);
			}
		}
		if (std::string(preset) != "broadleaf") // (a tree's low enough to brush only at its foot: its trunk)
			UASSERT(most > 0.05f);
		int f = 0;
		for (; f < 1200 && !b.resting(); f++)
			b.step(1 / 60.f, {});
		UASSERT(b.resting());
	}
}

// A large leaf is a bone of its own: a body brushing only its far end, nowhere near the stem it grows on, bends it
// (sprint 141: leaves rode their stem, and a body had to find its foot). And a plant's bending stays cheap.
void TestFlora::testLeavesBendWhereTouched()
{
	int tried = 0;
	double slowest = 0;
	size_t most_bones = 0;
	for (const Lineage &l : lineages(WORLD, (int)presets().size())) {
		const Traits t = traits(l, presets()[l.preset].group == std::string("Succulents") ? DESERT : JUNGLE);
		if (!t.lives || t.cover.on)
			continue;
		const Grown g = grown(t, l.seed);
		const bones::Finder find(g.graph);
		const std::vector<bones::Bone> all = bones::of(g.graph);
		most_bones = std::max(most_bones, all.size());
		// the largest leaf with its own bone
		int32_t bone = -1;
		for (size_t i = 0; i < g.graph.leaves.size(); i++)
			if (find.own(i) && (bone < 0 || all[find.leaf(i)].reach > all[bone].reach))
				bone = find.leaf(i);
		if (bone < 0 || all[bone].reach < 0.6f)
			continue;
		const bones::Bone &leaf = all[bone];
		UASSERT(leaf.parent >= 0 && leaf.parent < bone);
		// a body standing on it three quarters out, coming in from beside it
		bones::F3 at, side;
		for (int k = 0; k < 3; k++)
			at[k] = leaf.pivot[k] + 0.75f * (leaf.tip[k] - leaf.pivot[k]);
		const float wx = leaf.tip[0] - leaf.pivot[0], wz = leaf.tip[2] - leaf.pivot[2], wl = std::max(std::hypot(wx, wz), 1e-3f);
		side = { -wz / wl, 0, wx / wl };
		bend::Bend b(all);
		float moved = 0;
		const auto began = std::chrono::steady_clock::now();
		for (int f = 0; f < 60; f++) {
			const float s = 1.2f - f * 1.2f / 60; // (from 1.2 blocks off its side onto it)
			const bones::F3 a{ at[0] + side[0] * s, at[1] - 0.5f, at[2] + side[2] * s };
			b.step(1 / 60.f, { { a, { a[0], a[1] + 1.2f, a[2] }, 0.3f } });
			const bones::F3 tip = b.poses()[bone].point(leaf.tip);
			moved = std::max(moved, std::hypot(tip[0] - leaf.tip[0], tip[1] - leaf.tip[1], tip[2] - leaf.tip[2]));
		}
		const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() / 60;
		infostream << "flora leaves bend: " << presets()[l.preset].id << " " << all.size() << " bones, " << ms << " ms" << std::endl;
		slowest = std::max(slowest, ms);
		UASSERT(moved > 0.1f);
		int f = 0;
		for (; f < 1200 && !b.resting(); f++)
			b.step(1 / 60.f, {});
		UASSERT(b.resting());
		tried++;
	}
	infostream << "flora leaves bend: " << tried << " plants, the slowest " << slowest << " ms a frame, " << most_bones
			<< " bones the most" << std::endl;
	UASSERT(tried >= 10);
}

// A wood is a community: over a stretch of one site, most of its trees are one or two lineages (the two commonest
// in a window hold most of it), yet over a wide area several hold their own regions.
void TestFlora::testWoodsAreCommunities()
{
	// a wood is many species, some commoner, in clumps (sprint 140: the best fit always won, and a wood was one plant);
	// the harsher the site, the fewer do well there, and the more one holds it
	const Forest forest(WORLD, species());
	// (three places on the planet: which lineages are homed near one is the world's luck, sprint 170)
	const std::array<std::array<fix, 3>, 3> places{ { { ONE, 0, 0 }, { 0, ONE, 0 }, { 0, 0, -ONE } } };
	const auto mixOf = [&](const Site &site) {
		double distinct = 0, commonest = 0;
		int windows = 0;
		for (const std::array<fix, 3> &where : places)
		for (int32_t wz = 0; wz < 6144; wz += 768)
			for (int32_t wx = 0; wx < 6144; wx += 768) {
				std::map<int, int> here;
				int n = 0;
				for (int32_t z = wz; z < wz + 48; z += 4)
					for (int32_t x = wx; x < wx + 48; x += 4) {
						const uint32_t roll = (uint32_t)x * 73856093u ^ (uint32_t)z * 19349663u;
						int l = forest.choose(Forest::Layer::Canopy, site, { where, x, z, roll });
						if (l < 0)
							l = forest.choose(Forest::Layer::Understory, site, { where, x, z, roll });
						if (l < 0)
							continue;
						here[l]++;
						n++;
					}
				if (n == 0)
					continue;
				windows++;
				distinct += here.size();
				int most = 0;
				for (const auto &[_, c] : here)
					most = std::max(most, c);
				commonest += (double)most / n;
			}
		UASSERT(windows > 0);
		infostream << "flora communities: " << distinct / windows << " species a window, the commonest " << commonest / windows
				<< " of it" << std::endl;
		return std::make_pair(distinct / windows, commonest / windows);
	};
	const auto jungle = mixOf(JUNGLE), temperate = mixOf(TEMPERATE), taiga = mixOf(TAIGA);
	UASSERT(jungle.first >= 8);       // mixed
	UASSERT(jungle.second < 0.5);
	UASSERT(jungle.second > 0.15);    // yet some commoner: not noise
	UASSERT(taiga.first < jungle.first);
	UASSERT(taiga.second > jungle.second);
	UASSERT(temperate.first >= 5);
}

// Each lineage lives round its home: the same climate a world away grows other species (sprint 140)
void TestFlora::testContinentsDiffer()
{
	const Forest forest(WORLD, species());
	const auto speciesAt = [&](std::array<fix, 3> where) {
		std::set<int> out;
		for (int32_t z = 0; z < 512; z += 4)
			for (int32_t x = 0; x < 512; x += 4)
				for (const Forest::Layer layer : { Forest::Layer::Canopy, Forest::Layer::Shrub, Forest::Layer::Herb }) {
					const int l = forest.choose(layer, JUNGLE, { where, x, z, (uint32_t)x * 73856093u ^ (uint32_t)z * 19349663u });
					if (l >= 0)
						out.insert(l);
				}
		return out;
	};
	const std::set<int> here = speciesAt({ ONE, 0, 0 }), there = speciesAt({ -ONE, 0, 0 });
	int shared = 0;
	for (const int l : here)
		shared += there.count(l);
	infostream << "flora continents: " << here.size() << " and " << there.size() << " species, " << shared << " shared" << std::endl;
	UASSERT(here.size() >= 10 && there.size() >= 10);
	UASSERT(shared * 5 < (int)std::min(here.size(), there.size()));
}

// A lineage past the founders is its parent a few genes changed, homed near it
void TestFlora::testLinesDescend()
{
	const std::vector<Lineage> all = lineages(WORLD, 1000);
	int descended = 0, differ = 0;
	for (const Lineage &l : all) {
		if (l.parent < 0)
			continue;
		descended++;
		const Lineage &p = all.at(l.parent);
		UASSERT(l.parent < (int)(&l - all.data()));
		int changed = 0;
		for (int g = 0; g < (int)Gene::Count; g++)
			changed += l.genes[g] != p.genes[g];
		UASSERT(changed <= 8); // (a few, and its fruit started or stopped)
		differ += changed > 0;
		fix away = 0;
		for (int k = 0; k < 3; k++)
			away += terragen::mul(l.home[k] - p.home[k], l.home[k] - p.home[k]);
		UASSERT(away < ONE / 2); // (a chord under ~0.7: its home near its parent's, on the scale of their ranges)
	}
	UASSERT(descended > 600);
	UASSERT(differ * 10 > descended * 9);
}

// As voxels, a plant's the world's: every corner on the grid of the grain asked (x and z from a node's middle, y from
// its floor), whatever the plant; a coarser grain the same plant in fewer quads.
void TestFlora::testVoxelsAreTheWorlds()
{
	int checked = 0;
	for (const Lineage &l : lineages(WORLD, (int)presets().size())) {
		const Traits t = traits(l, JUNGLE);
		if (!t.lives || t.cover.on)
			continue;
		const Grown g = grown(t, l.seed);
		size_t finer = SIZE_MAX;
		for (const int32_t grain : { 16, 4, 1 }) {
			mesh::Opts o;
			o.leaves = mesh::Leaves::Voxels;
			o.leaf_grain = grain;
			const mesh::Mesh m = mesh::build(g.graph, o);
			UASSERTEQ(int, m.leaf_grain, grain);
			for (const mesh::Quad &q : m.quads)
				for (const auto &c : q.corner) {
					const float x = c[0] * grain + 0.5f, y = c[1] * grain, z = c[2] * grain + 0.5f;
					for (const float v : { x, y, z })
						UASSERT(std::fabs(v - std::round(v)) < 1e-3f);
				}
			// (sixteenths to quarters, fewer; at whole blocks a small plant's few cells can part, each its own cube)
			if (grain == 4)
				UASSERT(m.quads.size() <= finer);
			finer = m.quads.size();
		}
		checked++;
	}
	UASSERT(checked > 0);
}

// A coarser plant is the same plant from further off: no larger than its finest. Each side may snap to its grid by up
// to a voxel either way, but on the whole they don't stand out further: laid straight at the coarse grain, every point
// filled a whole voxel, and every plant stood larger (half a voxel a side at 8 a block), so seemed to shrink as it came
// near.
void TestFlora::testCoarserIsNoLarger()
{
	const auto extent = [](const mesh::Mesh &m) {
		std::array<float, 6> e{ 1e9f, 1e9f, 1e9f, -1e9f, -1e9f, -1e9f };
		for (const mesh::Quad &q : m.quads)
			for (const auto &c : q.corner)
				for (int a = 0; a < 3; a++) {
					e[a] = std::min(e[a], c[a]);
					e[a + 3] = std::max(e[a + 3], c[a]);
				}
		return e;
	};
	for (const int32_t grain : { 8, 4, 2 }) {
		double past = 0; // each side's stand past the finest's, in this grain's voxels, summed
		int sides = 0;
		for (const Lineage &l : lineages(WORLD, (int)presets().size())) {
			const Traits t = traits(l, JUNGLE);
			if (!t.lives || t.cover.on)
				continue;
			const Grown g = grown(t, l.seed);
			mesh::Opts o;
			o.leaves = mesh::Leaves::Voxels;
			o.wood = mesh::Wood::Thin;
			o.leaf_grain = 16;
			const mesh::Mesh fine = mesh::build(g.graph, o);
			o.leaf_grain = grain;
			const mesh::Mesh coarse = mesh::build(g.graph, o);
			if (fine.quads.empty() || coarse.quads.empty())
				continue;
			const auto f = extent(fine), c = extent(coarse);
			for (int a = 0; a < 3; a++) {
				past += (f[a] - c[a]) * grain + (c[a + 3] - f[a + 3]) * grain;
				sides += 2;
			}
		}
		UASSERT(sides > 0);
		UASSERT(std::fabs(past / sides) < 0.25); // (nor smaller)
	}
}

static bool grassy(const Lineage &l) { return presets()[l.preset].group == std::string("Grasses"); }

// The grasses are the sward's (sprint 170): chosen there and nowhere else, and a temperate field always has one
void TestFlora::testGrassesAreSwards()
{
	const Forest forest(WORLD, species());
	int grassed = 0, spots = 0;
	for (int32_t z = 0; z < 256; z += 4)
		for (int32_t x = 0; x < 256; x += 4) {
			const Forest::Spot spot{ { ONE, 0, 0 }, x, z, (uint32_t)x * 73856093u ^ (uint32_t)z * 19349663u };
			spots++;
			const int sward = forest.choose(Forest::Layer::Sward, TEMPERATE, spot);
			if (sward >= 0) {
				UASSERT(grassy(forest.all()[(size_t)sward]));
				grassed++;
			}
			for (const Forest::Layer layer : { Forest::Layer::Canopy, Forest::Layer::Understory, Forest::Layer::Shrub, Forest::Layer::Herb }) {
				const int l = forest.choose(layer, TEMPERATE, spot);
				UASSERT(l < 0 || !grassy(forest.all()[(size_t)l]));
			}
		}
	UASSERT(grassed == spots);
	// (a grass is never a plant by its height: layerOf only ever gives the four that are)
	UASSERT(Forest::layerOf(0) == Forest::Layer::Herb);
}

// The climate chooses the grass: spike and awned grasses where summers are dry, panicle and meadow grasses where it's
// cool and moist, reeds on a bank (each preset counted by what's chosen over a field)
void TestFlora::testClimatesChooseGrasses()
{
	const Forest forest(WORLD, species());
	const auto counted = [&](const Site &site) {
		std::map<std::string, int> out;
		for (int32_t z = 0; z < 512; z += 4)
			for (int32_t x = 0; x < 512; x += 4) {
				const int l = forest.choose(Forest::Layer::Sward, site, { { ONE, 0, 0 }, x, z, (uint32_t)x * 73856093u ^ (uint32_t)z * 19349663u });
				if (l >= 0)
					out[presets()[forest.all()[(size_t)l].preset].id]++;
			}
		std::string said;
		for (const auto &[id, n] : out)
			said += " " + id + " " + std::to_string(n);
		infostream << "flora grasses:" << said << std::endl;
		return out;
	};
	Site steppe = site(25, -15, -60), moist = site(-5, 55), bank = site(10, 10);
	bank.bank = true;
	auto dry = counted(steppe), cool = counted(moist), wet = counted(bank);
	UASSERT(dry["spike"] + dry["awned"] > dry["panicle"] + dry["reed"]);
	UASSERT(cool["panicle"] + cool["meadow"] + cool["sedge"] > cool["spike"] + cool["awned"]);
	UASSERT(wet["reed"] > 0);
	UASSERT(dry["reed"] == 0 && cool["reed"] == 0); // (a reed's roots stand in water: only on a bank)
	UASSERT(cool["spike"] + cool["awned"] == 0);     // (they rot in soaked ground)
}

// A block keeps its swards, on disk and sent, and lets one go when its ground node changes
void TestFlora::testSwardsKept(IGameDef *gamedef)
{
	const sward::Sward s{ 0xdeadbeef, Forest::idOf(3, TEMPERATE, 5), 12, 200, sward::State::Standing };
	for (bool disk : { true, false }) {
		MapBlock block({}, gamedef);
		block.setNodeNoCheck({ 2, 3, 4 }, MapNode(CONTENT_AIR));
		block.m_swards.set({ 2, 3, 4 }, s);
		std::stringstream ss(std::ios::binary | std::ios::in | std::ios::out);
		block.serialize(ss, SER_FMT_VER_HIGHEST_WRITE, disk, -1);
		MapBlock back({}, gamedef);
		back.deSerialize(ss, SER_FMT_VER_HIGHEST_WRITE, disk);
		const sward::Sward *got = back.m_swards.get({ 2, 3, 4 });
		UASSERT(got && *got == s);
		UASSERT(!back.m_swards.get({ 2, 3, 5 }));
	}
	MapBlock block({}, gamedef);
	block.m_swards.set({ 1, 1, 1 }, s);
	std::stringstream ss(std::ios::binary | std::ios::in | std::ios::out);
	block.serialize(ss, 34, true, -1);
	MapBlock back({}, gamedef);
	back.deSerialize(ss, 34, true);
	UASSERT(back.m_swards.empty());
}

// A grass's tuft (sprint 170): as tall as its traits say, standing on the ground round its foot, its heads its grain
// where it heads; coarser, fewer quads; the same seed the same tuft; and the heads show the kind: a spike grass's head
// is all fruit at its top, a panicle grass's spikelets hang below where its stem ends
void TestFlora::testTuftsFromGenes()
{
	for (const char *preset : { "meadow", "spike", "awned", "panicle", "reed", "sedge" }) {
		const Lineage l = of(preset);
		Site s = TEMPERATE;
		s.bank = true;
		const Traits t = traits(l, s);
		UASSERT(t.lives);
		const float tall = (float)t.gene(Gene::Height) / ONE;
		const mesh::Mesh fine = tuft::build(t, 7, 16), coarse = tuft::build(t, 7, 4), again = tuft::build(t, 7, 16);
		UASSERT(!fine.quads.empty());
		UASSERT(coarse.quads.size() < fine.quads.size());
		UASSERT(again.quads.size() == fine.quads.size() && again.quads[0].corner == fine.quads[0].corner);
		float top = 0, low = 1e9f, fruit = 0;
		for (const mesh::Quad &q : fine.quads)
			for (const auto &c : q.corner) {
				for (const float v : c)
					UASSERT(std::isfinite(v));
				top = std::max(top, c[1]);
				low = std::min(low, c[1]);
				UASSERT(std::hypot(c[0], c[2]) < tall + 0.5f);
				if (q.part == Part::Fruit)
					fruit++;
			}
		infostream << "flora tuft: " << preset << " " << fine.quads.size() << " quads, " << coarse.quads.size() << " coarse, top " << top << " of " << tall << std::endl;
		UASSERT(top <= tall + 2 / 16.f && top >= tall * 0.5f); // (within a voxel or two: a beam is a voxel across)
		UASSERT(low >= -0.05f);
		UASSERT(fruit > 0); // (every grass preset heads)
	}
}
