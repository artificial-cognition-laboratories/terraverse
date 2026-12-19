// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/define/species/species.h"
#include "tests/unit/test.h"

#include "src/client/views/game/far/bake/baked.h"
#include "src/client/views/game/far/land/faces.h"
#include "src/client/views/game/far/land/relief.h"
#include "src/client/views/game/far/tiles/tiling.h"
#include "src/engine/runtime/state/map/light/light.h"
#include <array>
#include <cmath>
#include <cstdio>

using namespace far;

/*
	Sprint 153: the levels agree. A far view whose levels each show their own land changes as it's flown over, and
	from orbit shows another planet than from the hills. Each patch of the land, built at every level, is seen from
	above as the shaders and the plant meshes draw it (its ground's colour, its painted plants mixed in as much as they
	cover, the colour of a plant voxel standing over it), and each level's mean over each part of the patch must be the
	finest's, within a tolerance.
*/
class TestFarLevels : public TestBase {
public:
	TestFarLevels() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestFarLevels"; }

	void runTests(IGameDef *gamedef);

	void testLevelsSeeTheSameLand();
};

static TestFarLevels g_test_instance;

void TestFarLevels::runTests(IGameDef *gamedef)
{
	set_light_curve(1.0f);
	TEST(testLevelsSeeTheSameLand);
}

namespace {

// the pass check's world (tests/checks/lib/probe.sh: probe_atlas_default)
const terragen::Atlas::Params PLANET{ 2607.5945876176133, 24, 85, 651.8986469044033, 0.95, 256 };
// a patch: one tile at this level, seen at every level from FINEST up; its parts PARTS a side
constexpr s32 PATCH = 4, FINEST = 0, PARTS = 4;

struct Mean
{
	double r = 0, g = 0, b = 0, area = 0;
	void add(const video::SColorf &c, double a) { r += c.r * a, g += c.g * a, b += c.b * a, area += a; }
	video::SColorf mean() const { return area > 0 ? video::SColorf((float)(r / area), (float)(g / area), (float)(b / area), 1) : video::SColorf(0, 0, 0, 0); }
};

// A patch's parts as a level shows them (PARTS² means, by j · PARTS + i)
std::array<Mean, PARTS * PARTS> seen(const Generator &gen, const Palette &palette, const TileKey &patch, s32 level);

} // namespace

void TestFarLevels::testLevelsSeeTheSameLand()
{
	const Baked b = Baked::load("terraverse");
	const Horizon h{ "TF28.dGVycmE", 1, b.content, terragen::shippedTuning(), species::preview() };
	const planet::Atlas atlas = planet::Atlas::resident(PLANET);
	const Generator gen(h, atlas, planet::Atlas::HOME);
	const Tiling tiling(atlas.body(planet::Atlas::HOME));
	int patches = 0;
	float worst = 0;
	for (const TileKey &root : tiling.roots()) {
		const s32 n = 1 << (root.level - PATCH);
		for (s32 z = 0; z < n && patches < 3; z++)
			for (s32 x = 0; x < n && patches < 3; x++) {
				const TileKey patch{ PATCH, root.x * n + x, root.z * n + z, root.face };
				if (!tiling.within(patch))
					continue;
				// (mostly land, by its own coarse tile, cheap: only then its finest, every level's tiles)
				const Tile whole = gen.build(patch);
				int land = 0;
				for (s32 j = 0; j < TILE; j++)
					for (s32 i = 0; i < TILE; i++)
						land += !whole.at(i, j).space && whole.at(i, j).water <= whole.at(i, j).ground;
				if (land < TILE * TILE / 2)
					continue; // (a part's compared only where it's all there at both levels, below)
				const std::array<Mean, PARTS * PARTS> finest = seen(gen, b.palette, patch, FINEST);
				patches++;
				std::printf("  patch (%d, %d) of grid %d\n", patch.x, patch.z, patch.face);
				for (s32 level = FINEST; level <= PATCH; level++) {
					const std::array<Mean, PARTS * PARTS> got = seen(gen, b.palette, patch, level);
					float off = 0;
					video::SColorf all(0, 0, 0, 1);
					for (size_t p = 0; p < got.size(); p++) {
						// (a part all there at both levels: a seam's or a grid edge's weighs what's there by level)
						const double full = (double)(patch.span() / PARTS) * (patch.span() / PARTS);
						if (got[p].area < 0.99 * full || finest[p].area < 0.99 * full)
							continue;
						const video::SColorf a = got[p].mean(), f = finest[p].mean();
						off = std::max({ off, std::fabs(a.r - f.r), std::fabs(a.g - f.g), std::fabs(a.b - f.b) });
						all = video::SColorf(all.r + a.r / got.size(), all.g + a.g / got.size(), all.b + a.b / got.size(), 1);
					}
					std::printf("    level %d: mean (%.3f, %.3f, %.3f), its parts off the finest's by %.3f at most\n", level,
							all.r, all.g, all.b, off);
					worst = std::max(worst, off);
				}
			}
		if (patches >= 3)
			break;
	}
	UASSERT(patches > 0); // (else no patch mostly land: nothing compared)
	std::printf("  worst %.3f\n", worst);
	UTEST(worst < 0.05f, "a level's part of a patch is off the finest's by %.3f", worst);
}

namespace {

std::array<Mean, PARTS * PARTS> seen(const Generator &gen, const Palette &palette, const TileKey &patch, s32 level)
{
	std::array<Mean, PARTS * PARTS> out;
	const s32 n = 1 << (patch.level - level);
	const int64_t x0 = (int64_t)patch.x * patch.span(), z0 = (int64_t)patch.z * patch.span(), part = patch.span() / PARTS;
	for (s32 tz = 0; tz < n; tz++)
		for (s32 tx = 0; tx < n; tx++) {
			const TileKey key{ level, patch.x * n + tx, patch.z * n + tz, patch.face };
			const Tile tile = gen.build(key);
			const Relief r = relief(tile, palette);
			const std::vector<float> &plants = r.plants;
			// each cell's highest plant voxel: what's seen of it from above
			std::vector<const PlantVoxel *> highest((size_t)TILE * TILE, nullptr);
			for (const PlantVoxel &v : tile.plants)
				if (v.i >= 0 && v.i < TILE && v.j >= 0 && v.j < TILE) {
					const PlantVoxel *&h = highest[(size_t)v.j * TILE + v.i];
					if (!h || v.y > h->y)
						h = &v;
				}
			const s32 s = key.cell();
			for (s32 j = 0; j < TILE; j++)
				for (s32 i = 0; i < TILE; i++) {
					const Cell &c = tile.at(i, j);
					if (c.space)
						continue;
					const video::SColor packed(r.tops[Relief::texel(0, i, j)]);
					video::SColorf colour(packed);
					const PlantVoxel *v = highest[(size_t)j * TILE + i];
					if (v && (float)v->y + s - 0.5f > r.heights[Relief::texel(0, i, j)]) {
						colour = faces::rgb(v->colour);
					} else if (c.water <= c.ground) {
						const float *p = &plants[((size_t)j * TILE + i) * 4];
						const video::SColorf plant = faces::rgb((u32)p[1]);
						colour = video::SColorf(colour.r + (plant.r - colour.r) * p[0], colour.g + (plant.g - colour.g) * p[0],
								colour.b + (plant.b - colour.b) * p[0], 1);
					}
					const int64_t bx = (int64_t)key.x * key.span() + (int64_t)i * s - x0, bz = (int64_t)key.z * key.span() + (int64_t)j * s - z0;
					out[(size_t)(bz / part) * PARTS + (size_t)(bx / part)].add(colour, (double)s * s);
				}
		}
	return out;
}

} // namespace
