// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/define/species/species.h"
#include "tests/unit/test.h"

#include "src/client/views/game/far/bake/baked.h"
#include "src/client/views/game/far/land/relief.h"
#include "src/client/views/game/far/tiles/tiling.h"
#include "src/client/render/map/mesh/coarsen.h"
#include "src/engine/runtime/state/map/light/light.h"
#include <array>
#include <cmath>

using namespace far;

/*
	A far tile's relief (sprint 146): what the GPU marches. Its finest level is
	the tile's cells, its others each the mean of the four under it rounded to
	its voxel, its levels laid out without overlapping.
*/
class TestFarRelief : public TestBase {
public:
	TestFarRelief() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestFarRelief"; }

	void runTests(IGameDef *gamedef);

	void testLayout();
	void testLevels();
	void testCorners();
	void testSeam();
};

static TestFarRelief g_test_instance;

void TestFarRelief::runTests(IGameDef *gamedef)
{
	set_light_curve(1.0f);
	TEST(testLayout);
	TEST(testLevels);
	TEST(testCorners);
	TEST(testSeam);
}

namespace {

// the pass check's world (tests/checks/lib/probe.sh: probe_atlas_default)
const terragen::Atlas::Params PLANET{ 2607.5945876176133, 24, 85, 651.8986469044033, 0.95, 256 };

// tiles at `level` under the first root, along its first row, that are in its grid
std::vector<TileKey> tilesAt(const Tiling &tiling, s32 level, int count);

} // namespace

void TestFarRelief::testLayout()
{
	// every level's every cell its own texel, inside the texture
	std::vector<int> used((size_t)Relief::WIDE * Relief::HIGH, 0);
	for (int k = 0; k < Relief::LEVELS; k++)
		for (s32 j = 0; j < (TILE >> k); j++)
			for (s32 i = 0; i < (TILE >> k); i++) {
				const size_t at = Relief::texel(k, i, j);
				UASSERT(at < used.size());
				used[at]++;
			}
	for (int n : used)
		UASSERT(n <= 1);
}

void TestFarRelief::testLevels()
{
	const Baked b = Baked::load("terraverse");
	const Horizon h{ "TF28.dGVycmE", 1, b.content, terragen::shippedTuning(), species::preview() };
	const planet::Atlas atlas = planet::Atlas::resident(PLANET);
	const Generator gen(h, atlas, planet::Atlas::HOME);
	const Tiling tiling(atlas.body(planet::Atlas::HOME));
	int wet = 0, dry = 0;
	for (const s32 level : { 0, 3 })
		for (const TileKey &key : tilesAt(tiling, level, 8)) {
			const Tile tile = gen.build(key);
			const Relief r = relief(tile, b.palette);
			const float cell = (float)key.cell();
			// the finest: a dry cell's top on a face its voxel can stand at, within its neighbours' ground (the
			// field's a mean of theirs); a wet one at its water
			for (s32 j = 0; j < TILE; j++)
				for (s32 i = 0; i < TILE; i++) {
					const Cell &c = tile.at(i, j);
					const float got = r.heights[Relief::texel(0, i, j)];
					if (c.space) {
						UASSERTEQ(float, got, Relief::NO);
						continue;
					}
					UASSERT(r.tops[Relief::texel(0, i, j)] >> 24 == 0xff);
					if (c.water > c.ground) {
						wet++;
						UASSERTEQ(float, got, (float)c.water + 0.5f);
						continue;
					}
					dry++;
					UASSERT(std::fmod(got + 0.5f, cell) == 0);
					float low = (float)c.ground, high = low;
					for (s32 b = -1; b <= 1; b++)
						for (s32 a = -1; a <= 1; a++)
							if (!tile.at(i + a, j + b).space) {
								low = std::min(low, (float)tile.at(i + a, j + b).ground);
								high = std::max(high, (float)tile.at(i + a, j + b).ground);
							}
					UASSERT(got >= low - cell && got <= high + 1 + cell);
				}
			// coarser: dry ones on their voxel's grid, and within the box
			for (int k = 1; k < Relief::LEVELS; k++)
				for (s32 j = 0; j < (TILE >> k); j++)
					for (s32 i = 0; i < (TILE >> k); i++) {
						const float hgt = r.heights[Relief::texel(k, i, j)];
						if (hgt == Relief::NO)
							continue;
						UASSERT(hgt >= r.low && hgt <= r.high);
						const float voxel = cell * (float)(1 << k);
						const bool on_grid = std::fmod(hgt + 0.5f, voxel) == 0;
						const bool water = std::fmod(hgt, 1.f) == 0.5f;
						UASSERT(on_grid || water);
					}
		}
	infostream << "TestFarRelief: " << dry << " dry cells and " << wet << " wet checked" << std::endl;
	UASSERT(dry > 0);
}

// A box stands over its corner along the atlas's up there (far_globe_shader: boxVertex): where the mesh's own
// bending (Tiling::point) puts that height, to within a hundredth of a block.
void TestFarRelief::testCorners()
{
	const planet::Atlas atlas = planet::Atlas::resident(PLANET);
	const Tiling tiling(atlas.body(planet::Atlas::HOME));
	double worst = 0;
	for (const s32 level : { 0, 3, 6 })
		for (const TileKey &key : tilesAt(tiling, level, 4)) {
			const std::vector<float> corners = tiling.corners(key);
			const Tiling::Vec mid = tiling.middle(key);
			for (const s32 at : { 0, TILE / 2, TILE })
				for (const double h : { -40.0, 0.0, 30.0, 250.0 }) {
					const size_t c = ((size_t)at * (TILE + 1) + at) * 6;
					const double px = corners[c], py = corners[c + 1], pz = corners[c + 2];
					const double ux = corners[c + 3], uy = corners[c + 4], uz = corners[c + 5], ul = 1;
					const Tiling::Vec want = tiling.point(key, at * key.cell() - 0.5, h, at * key.cell() - 0.5);
					const double dx = px + ux / ul * h - (want.x - mid.x), dy = py + uy / ul * h - (want.y - mid.y),
						dz = pz + uz / ul * h - (want.z - mid.z);
					worst = std::max(worst, std::sqrt(dx * dx + dy * dy + dz * dz));
				}
		}
	infostream << "TestFarRelief: a box's corner is at most " << worst << " blocks from the mesh's" << std::endl;
	UASSERT(worst < 0.01);
}

// Where near meets far: a tile of blocks' finest tops against the near ground's own, made as the near world makes
// them (ground::corner at each corner, the field through them built as a Top, coarsened to a whole node as the
// near Field's coarsest level is: detail::coarsen). Its colours aren't held here: the near world's are its tiles'.
void TestFarRelief::testSeam()
{
	const Baked b = Baked::load("terraverse");
	const Horizon h{ "TF28.dGVycmE", 1, b.content, terragen::shippedTuning(), species::preview() };
	const planet::Atlas atlas = planet::Atlas::resident(PLANET);
	const Generator gen(h, atlas, planet::Atlas::HOME);
	const Tiling tiling(atlas.body(planet::Atlas::HOME));
	int same = 0, off = 0, other = 0, worst = 0;
	for (const TileKey &key : tilesAt(tiling, 0, 16)) {
		const Tile tile = gen.build(key);
		const Relief r = relief(tile, b.palette);
		for (s32 j = 1; j < TILE - 1; j++)
			for (s32 i = 1; i < TILE - 1; i++) {
				const Cell &c = tile.at(i, j);
				bool all = !(c.water > c.ground);
				for (s32 v = -1; v <= 1; v++)
					for (s32 u = -1; u <= 1; u++)
						all = all && !tile.at(i + u, j + v).space;
				if (!all)
					continue;
				ground::Top top{};
				for (int q = 0; q < 4; q++) {
					const s32 cx = q & 1, cz = q >> 1;
					std::array<ground::Column, 4> around;
					for (int bb = 0; bb < 2; bb++)
						for (int a = 0; a < 2; a++) {
							const Cell &n = tile.at(i - 1 + cx + a, j - 1 + cz + bb);
							around[a + 2 * bb] = ground::Column{ ground::Kind::Loose, n.ground + 1, (int)n.rise };
						}
					top.corners[q] = ground::corner(around, (size_t)((1 - cx) + 2 * (1 - cz))) - c.ground * ground::STEPS;
				}
				top.build(2 * ground::STEPS);
				const int node = detail::coarsen(top, ground::STEPS).cells[0][0];
				if (node <= 0 || node >= 2 * ground::STEPS) {
					other++; // the field under the node, or over the one above: another node's top there
					continue;
				}
				const float near = (float)c.ground + (float)node / ground::STEPS; // its top face
				const float far = r.heights[Relief::texel(0, i, j)] + 0.5f;
				const int d = (int)std::lround(std::abs(near - far));
				(d == 0 ? same : off)++;
				worst = std::max(worst, d);
			}
	}
	infostream << "TestFarRelief: at the seam " << same << " tops as the near ground's, " << off << " off (worst " << worst
			   << " blocks); " << other << " the near ground puts in another node" << std::endl;
	UASSERT(same > 1000);
	UASSERT(off * 100 <= same); // at most a percent, by rounding a field's mean
	UASSERT(worst <= 1);
}

namespace {

std::vector<TileKey> tilesAt(const Tiling &tiling, s32 level, int count)
{
	std::vector<TileKey> out;
	for (const TileKey &root : tiling.roots()) {
		const s32 n = 1 << (root.level - level);
		for (s32 x = 0; x < n && (int)out.size() < count; x++) {
			const TileKey key{ level, root.x * n + x, root.z * n + n / 2, root.face };
			if (tiling.within(key))
				out.push_back(key);
		}
		if ((int)out.size() >= count)
			break;
	}
	return out;
}

} // namespace
