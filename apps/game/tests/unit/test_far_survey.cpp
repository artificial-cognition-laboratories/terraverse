// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/define/species/species.h"
#include "tests/unit/test.h"

#include "src/client/views/game/far/bake/baked.h"
#include "src/client/views/game/far/land/survey.h"
#include "src/client/views/game/far/tiles/tiling.h"
#include "src/engine/build/make/land/atlas_land.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <numeric>

using namespace far;

/*
	A far tile's land read where it changes and filled between (sprint 149, far/land/survey.h): smooth ground read
	sparsely and filled true, a cliff and a shore read where they are, no land left out, and two tiles deciding the
	cells they share the same way; and a surveyed tile of a real planet near its land.
*/
class TestFarSurvey : public TestBase {
public:
	TestFarSurvey() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestFarSurvey"; }

	void runTests(IGameDef *gamedef);

	void testSmooth();
	void testCliff();
	void testShore();
	void testNoLand();
	void testNeighbours();
	void testRough();
	void testCrossings();
	void testAtlasLand();
};

static TestFarSurvey g_test_instance;

void TestFarSurvey::runTests(IGameDef *gamedef)
{
	TEST(testSmooth);
	TEST(testCliff);
	TEST(testShore);
	TEST(testNoLand);
	TEST(testNeighbours);
	TEST(testRough);
	TEST(testCrossings);
	TEST(testAtlasLand);
}

namespace {

constexpr s32 N = TILE + 2;

// ground at a height (blocks, sixteenths' worth in `rise`), water to `water` where it's over the ground
terra::Column columnAt(double height, s32 water = INT32_MIN);
// a survey of land at `height(i, j)` (blocks), everywhere `land` says; its reads counted in `reads`
survey::Read surveyed(const std::function<double(s32, s32)> &height, const std::function<bool(s32, s32)> &land = nullptr,
		const std::function<s32(s32, s32)> &water = nullptr, survey::Ask::Reading reading = survey::Ask::Reading::Changes);
double heightOf(const terra::Column &c) { return c.height + (c.rise + 8) / 16.0; }
const terra::Column &at(const survey::Read &r, s32 i, s32 j) { return *r.columns[(size_t)(j + 1) * N + (i + 1)]; }

} // namespace

void TestFarSurvey::testSmooth()
{
	// a gentle slope: read sparsely, every cell within a sixteenth of it
	const auto slope = [](s32 i, s32 j) { return 40 + 0.05 * i + 0.03 * j; };
	const survey::Read r = surveyed(slope);
	UASSERT(r.reads < (size_t)(N * N) / 3);
	for (s32 j = -1; j <= TILE; j++)
		for (s32 i = -1; i <= TILE; i++)
			UASSERT(std::abs(heightOf(at(r, i, j)) - slope(i, j)) <= 1 / 16.0 + 1e-6);
}

void TestFarSurvey::testCrossings()
{
	// a sketch's: only where its lines cross, however rough the land between, every land cell filled from them
	const auto rough = [](s32 i, s32 j) { return 40 + 6 * std::sin(i * 0.9) + 4 * std::cos(j * 1.3); };
	const survey::Read r = surveyed(rough, nullptr, nullptr, survey::Ask::Reading::Crossings);
	UASSERTEQ(size_t, r.reads, (size_t)49); // (7 lines each way)
	for (const std::optional<terra::Column> &c : r.columns)
		UASSERT(c);
	// where land ends, its runs' ends read too, and nothing past them filled
	const auto island = [](s32 i, s32 j) { return i >= 3 && i <= 20 && j >= 5 && j <= 28; };
	const survey::Read s = surveyed(rough, island, nullptr, survey::Ask::Reading::Crossings);
	for (s32 j = -1; j <= TILE; j++)
		for (s32 i = -1; i <= TILE; i++)
			UASSERT((bool)s.columns[(size_t)(j + 1) * N + (i + 1)] == island(i, j));
}

void TestFarSurvey::testCliff()
{
	// a cliff 20 blocks high across the tile at i = 13: both its sides read, as they stand
	const auto cliff = [](s32 i, s32 j) { return i < 13 ? 10.0 : 30.0; };
	const survey::Read r = surveyed(cliff);
	for (s32 j = -1; j <= TILE; j++) {
		UASSERTEQ(s32, at(r, 12, j).height, 10);
		UASSERTEQ(s32, at(r, 13, j).height, 30);
	}
}

void TestFarSurvey::testShore()
{
	// a lake over flat ground for i < 9: wet exactly there, the ground under it as it is
	const auto flat = [](s32, s32) { return 5.0; };
	const survey::Read r = surveyed(flat, nullptr, [](s32 i, s32) { return i < 9 ? 8 : INT32_MIN; });
	for (s32 j = -1; j <= TILE; j++)
		for (s32 i = -1; i <= TILE; i++) {
			const terra::Column &c = at(r, i, j);
			UASSERTEQ(bool, c.water > c.height, i < 9);
			UASSERTEQ(s32, c.height, 5);
		}
}

void TestFarSurvey::testNoLand()
{
	// past a region's edge at j = 20 there's no land: none there, and every cell before it as it is
	const auto slope = [](s32 i, s32 j) { return 3 + 0.25 * i; };
	const survey::Read r = surveyed(slope, [](s32, s32 j) { return j < 20; });
	for (s32 j = -1; j <= TILE; j++)
		for (s32 i = -1; i <= TILE; i++) {
			const std::optional<terra::Column> &c = r.columns[(size_t)(j + 1) * N + (i + 1)];
			UASSERTEQ(bool, (bool)c, j < 20);
			if (c)
				UASSERT(std::abs(heightOf(*c) - slope(i, j)) <= 1 / 16.0 + 1e-6);
		}
}

void TestFarSurvey::testNeighbours()
{
	// rough land read by a tile and its east neighbour: the column they share (this one's i = TILE, its i = 0) the
	// same in both, whatever was read or filled
	const auto rough = [](s32 i, s32 j) { return 20 + 6 * std::sin(i * 0.37) * std::cos(j * 0.21) + (i > 40 ? 9 : 0); };
	const survey::Read west = surveyed(rough), east = surveyed([&](s32 i, s32 j) { return rough(i + TILE, j); });
	for (s32 j = 0; j <= TILE; j++) {
		UASSERTEQ(s32, at(west, TILE, j).height, at(east, 0, j).height);
		UASSERTEQ(s32, at(west, TILE, j).rise, at(east, 0, j).rise);
	}
}

void TestFarSurvey::testRough()
{
	// hills a few blocks high every ten or twenty, a step across them: what's filled stays near the land
	const auto rough = [](s32 i, s32 j) {
		return 20 + 5 * std::sin(i * 0.31 + 1) * std::cos(j * 0.23) + 2 * std::sin(i * 0.6 + j * 0.45) + (i + j / 3 > 20 ? 6 : 0);
	};
	const survey::Read r = surveyed(rough);
	double worst = 0, sum = 0;
	for (s32 j = -1; j <= TILE; j++)
		for (s32 i = -1; i <= TILE; i++) {
			const double by = std::abs(heightOf(at(r, i, j)) - rough(i, j));
			worst = std::max(worst, by);
			sum += by;
		}
	infostream << "survey: rough land, " << r.reads << " reads, off by " << sum / (N * N) << " on average, the most " << worst << std::endl;
	UASSERT(sum / (N * N) < 0.15 && worst < 3.5);
}

// A level-1 tile is surveyed (sprint 149, far/land/survey.h): read where its land changes, filled between. Its cells'
// ground stays near the columns AtlasLand builds at them: on this planet, the steepest (8 192 blocks round, a block
// up a block across), a quarter of a cell off on average and under one at p90 (a step between reads, missed, is a few
// cells at most), their tops nearly always AtlasLand's.
void TestFarSurvey::testAtlasLand()
{
	// (the far tests' planet: TestFar's)
	const planet::Atlas atlas = planet::Atlas::resident(terragen::Atlas::standard(8192 / (2 * M_PI)));
	const Baked b = Baked::load("terraverse");
	Generator gen(Horizon{ "TF28.dGVycmE", 1, b.content, terragen::shippedTuning(), species::preview() }, atlas, planet::Atlas::HOME);
	terra::AtlasLand::Reader land(gen.land());
	const Tiling t(atlas.body(planet::Atlas::HOME));
	const TileKey seg = t.roots()[0];
	std::vector<double> bys; // blocks
	int tops = 0;
	for (const TileKey key : { TileKey{ 1, 1, 20, seg.face }, TileKey{ 1, 4, 24, seg.face } }) {
		const Tile tile = gen.build(key);
		for (s32 j = 0; j < TILE; j++)
			for (s32 i = 0; i < TILE; i++) {
				const Cell &c = tile.at(i, j);
				if (c.space)
					continue;
				const planet::Atlas::Node n = atlas.node(planet::Atlas::Cell(planet::Atlas::HOME, t.cell(key, i, j)));
				const terra::Column *column = land.column(n);
				UASSERT(column);
				bys.push_back(std::abs(c.ground + c.rise / 16.0 - (column->height + column->rise / 16.0)));
				const std::optional<MapNode> top = land.node({ n.x, column->height, n.z });
				tops += top && top->getContent() != c.top.getContent(); // (as above: the ground's own layer trimmed)
			}
	}
	UASSERT(bys.size() > 1500);
	std::sort(bys.begin(), bys.end());
	const double mean = std::accumulate(bys.begin(), bys.end(), 0.0) / (double)bys.size(), p90 = bys[bys.size() * 9 / 10];
	infostream << "far: a surveyed tile's " << bys.size() << " cells off their columns by " << mean << " blocks on average, "
			   << p90 << " at p90, " << bys.back() << " at most; " << tops << " wear another top" << std::endl;
	const double cell = 2; // blocks
	UTEST(mean < 0.35 * cell && p90 <= cell, "a surveyed tile's cells off their columns by %.2f blocks on average, %.2f at p90", mean, p90);
	UTEST(tops * 20 < (int)bys.size(), "%d of %zu cells wear another top", tops, bys.size());
}

namespace {

terra::Column columnAt(double height, s32 water)
{
	terra::Column c{};
	const s32 fine = (s32)std::lround(height * 16); // (as the survey counts: height · 16 + rise + 8)
	c.height = fine >> 4;
	c.rise = (fine & 15) - 8;
	c.top_end = c.height - 1;
	c.filler_end = c.height - 3;
	c.soil_top = c.height;
	c.water = water > c.height ? water : c.height;
	c.water_above = water > c.height;
	return c;
}

survey::Read surveyed(const std::function<double(s32, s32)> &height, const std::function<bool(s32, s32)> &land,
		const std::function<s32(s32, s32)> &water, survey::Ask::Reading reading)
{
	return survey::of({ /* land */ [&](s32 i, s32 j) { return !land || land(i, j); },
			/* read */ [&](s32 i, s32 j) { return columnAt(height(i, j), water ? water(i, j) : INT32_MIN); },
			/* limit */ 1.f, /* reading */ reading });
}

} // namespace
