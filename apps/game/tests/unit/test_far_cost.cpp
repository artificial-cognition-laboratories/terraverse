// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/shared/game/species/species.h"
#include "tests/unit/test.h"
#include "tests/unit/cpu_time.h"

#include "src/client/views/game/far/bake/baked.h"
#include "src/client/views/game/far/land/terrain.h"
#include "src/client/views/game/far/tiles/tiling.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/stages.h"
#include "library/universe/worlds/gen/terra/terragen/src/spec/code.h"
#include "src/shared/platform/system/filesys.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numeric>

using namespace far;

/*
	What a far tile costs to make (sprint 149): the same tiles each time, under the flight's path, built and
	sketched one at a time on one thread and timed by its CPU clock, so the machine's other work doesn't move it
	(the flight, TestFarPass, is the measure of what's seen; this, of what a change saves). A measure, not a check:
	set FAR_COST=1 (FAR_COST_CODE, a world code, Red Steppe's by default; FAR_COST_PLACES, places along the path, 12;
	FAR_COST_FIRST, only the first builds; FAR_COST_SKETCHED, each sketched first, its first the sketch's;
	FAR_COST_LEVEL, that level's tiles only; FAR_COST_AGAIN, each built and sketched again that many times, to profile
	them warm) and read its FARCOST lines: each level's land tiles' first build, a build again, and a sketch, p50 and
	mean, ms (again: each time's).
*/
class TestFarCost : public TestBase {
public:
	TestFarCost() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestFarCost"; }

	void runTests(IGameDef *gamedef);

	void testCost();
};

static TestFarCost g_test_instance;

void TestFarCost::runTests(IGameDef *gamedef)
{
	TEST(testCost);
}

namespace {

constexpr s32 FINEST = 0, COARSEST = 7; // levels measured
// the tiles round `point` (blocks from the planet's centre) at each level: the one under it and its 8 neighbours
std::vector<TileKey> around(const Tiling &tiling, const Tiling::Vec &point);
void report(const char *what, s32 level, std::vector<double> ms);

} // namespace

void TestFarCost::testCost()
{
	if (!std::getenv("FAR_COST")) {
		infostream << "TestFarCost: a measure; set FAR_COST=1 to run it" << std::endl;
		return;
	}
	const Baked b = Baked::load("terraverse");
	const char *code = std::getenv("FAR_COST_CODE") ? std::getenv("FAR_COST_CODE") : "TF28.Z3E3cTNyZnc.BAKAqoCAAWZAgICAgICAgICCVQ";
	terragen::Atlas::Params params = terragen::Atlas::standard(terragen::WorldCode::decode(code).size / (2 * M_PI));
	params.height = 256;
	const planet::Atlas atlas(params);
	const Horizon h{ code, 1, b.content, terragen::shippedTuning(), species::preview() };
	const std::string shapes = fs::TempPath() + DIR_DELIM "far-cost-shapes";
	fs::RecursiveDelete(shapes);
	const Generator gen(h, atlas, planet::Atlas::HOME, shapes);
	const Tiling tiling(atlas.body(planet::Atlas::HOME));
	const double sea = params.radius + h.water_level + 1;
	const int places = std::getenv("FAR_COST_PLACES") ? std::atoi(std::getenv("FAR_COST_PLACES")) : 12;
	const s32 only = std::getenv("FAR_COST_LEVEL") ? std::atoi(std::getenv("FAR_COST_LEVEL")) : -1;
	const int again = std::getenv("FAR_COST_AGAIN") ? std::max(1, std::atoi(std::getenv("FAR_COST_AGAIN"))) : 1;
	// (each tile built twice: first as a flight meets it, its region's caches filling; then again, what it costs alone)
	std::vector<std::vector<double>> first(COARSEST + 1), built(COARSEST + 1), sketched(COARSEST + 1);
	terragen::stages::start(); // (terragen's own stages, the whole run's: where its share of the time goes)
	const double began = threadCpuMs();
	for (int p = 0; p < places; p++) {
		const double a = 0.05 + p * 0.37; // (radians round the flight's great circle: apart, none twice)
		for (const TileKey &key : around(tiling, { sea * std::cos(a), 0, sea * std::sin(a) })) {
			if (only >= 0 && key.level != only)
				continue;
			double t = threadCpuMs();
			// (FAR_COST_SKETCHED: sketched first, as a fast flight meets a tile: the sketch pays for what's new)
			const bool sketched_first = std::getenv("FAR_COST_SKETCHED");
			const Tile tile = sketched_first ? gen.sketch(key) : gen.build(key);
			const double cold = threadCpuMs() - t;
			// (land's tiles only: the sea's are cheap, and would be most of the measure)
			size_t land = 0;
			for (const Cell &c : tile.cells)
				land += !c.space && c.ground >= c.water;
			if (land * 2 < tile.cells.size())
				continue;
			first[key.level].push_back(cold);
			if (std::getenv("FAR_COST_FIRST"))
				continue; // (the first builds alone: to profile them)
			t = threadCpuMs();
			for (int r = 0; r < again; r++)
				gen.build(key);
			built[key.level].push_back((threadCpuMs() - t) / again);
			t = threadCpuMs();
			for (int r = 0; r < again; r++)
				gen.sketch(key);
			sketched[key.level].push_back((threadCpuMs() - t) / again);
		}
	}
	const double all = threadCpuMs() - began;
	const terragen::stages::Totals stages = terragen::stages::stop();
	double land = 0;
	for (size_t k = 0; k < stages.ns.size(); k++) {
		land += (double)stages.ns[k] / 1e6;
		rawstream << "FARCOST terragen " << terragen::stages::NAMES[k] << ": " << (double)stages.ns[k] / 1e6 << " ms, "
				  << stages.calls[k] << " calls" << std::endl;
	}
	rawstream << "FARCOST in all " << all << " ms, terragen's " << land << " ms" << std::endl;
	for (s32 l = FINEST; l <= COARSEST; l++) {
		report("first", l, first[l]);
		report("build", l, built[l]);
		report("sketch", l, sketched[l]);
	}
}

namespace {

std::vector<TileKey> around(const Tiling &tiling, const Tiling::Vec &point)
{
	const auto away = [&](const TileKey &k) {
		const Tiling::Vec m = tiling.middle(k);
		return std::hypot(m.x - point.x, m.y - point.y, m.z - point.z);
	};
	TileKey under = *std::min_element(tiling.roots().begin(), tiling.roots().end(),
			[&](const TileKey &a, const TileKey &b) { return away(a) < away(b); });
	std::vector<TileKey> out;
	const auto child = [](const TileKey &k, s32 c) { return TileKey{ k.level - 1, k.x * 2 + (c & 1), k.z * 2 + (c >> 1), k.face }; };
	while (under.level > FINEST) {
		TileKey best = child(under, 0);
		for (s32 c = 1; c < 4; c++)
			if (away(child(under, c)) < away(best))
				best = child(under, c);
		under = best;
		if (under.level <= COARSEST)
			for (s32 dz = -1; dz <= 1; dz++)
				for (s32 dx = -1; dx <= 1; dx++) {
					const TileKey k{ under.level, under.x + dx, under.z + dz, under.face };
					if (k.x >= 0 && k.z >= 0 && tiling.within(k))
						out.push_back(k);
				}
	}
	return out;
}

void report(const char *what, s32 level, std::vector<double> ms)
{
	if (ms.empty())
		return;
	std::sort(ms.begin(), ms.end());
	rawstream << "FARCOST L" << level << " " << what << ": p50 " << ms[ms.size() / 2] << " mean "
			  << std::accumulate(ms.begin(), ms.end(), 0.0) / (double)ms.size() << " max " << ms.back() << " ms, " << ms.size()
			  << " tiles" << std::endl;
}

} // namespace
