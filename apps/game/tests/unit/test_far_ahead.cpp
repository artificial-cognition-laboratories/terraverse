// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/define/species/species.h"
#include "tests/unit/test.h"

#include "src/client/views/game/far/land/terrain.h"
#include "src/client/views/game/far/tiles/key.h"
#include "src/client/views/game/far/tiles/order.h"
#include "src/client/views/game/far/tiles/tilecache.h"
#include "src/client/views/game/far/tiles/tiling.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"
#include <chrono>
#include <cstdlib>
#include <cmath>
#include <filesystem>
#include <set>
#include <tuple>

using namespace far;
namespace stdfs = std::filesystem;

// Sprint 147: a world's coarse far land made ahead, with whatever time the workers have (order::forehand), and kept
class TestFarAhead : public TestBase {
public:
	TestFarAhead() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestFarAhead"; }

	void runTests(IGameDef *gamedef);

	void testCoarsestFirstAndWhole();
	void testHeldTilesNeverSwept();
};

static TestFarAhead g_test_instance;

void TestFarAhead::runTests(IGameDef *gamedef)
{
	TEST(testCoarsestFirstAndWhole);
	TEST(testHeldTilesNeverSwept);
}

// A new world's planet (radius 50k): every tile from level FOREHAND up, each once, within the tiling, coarsest first,
// a whole level's worth at each (each tile's four children there, where they're within), and under the most
void TestFarAhead::testCoarsestFirstAndWhole()
{
	terragen::Atlas::Params params = terragen::Atlas::standard(50000);
	params.height = 256; // (as the far pass: a tile's the same whatever the map's height)
	const planet::Atlas atlas(params);
	const Tiling tiling(atlas.body(planet::Atlas::HOME));
	const auto started = std::chrono::steady_clock::now();
	const std::vector<TileKey> ahead = order::forehand(tiling);
	const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
	rawstream << "TestFarAhead: " << ahead.size() << " tiles ahead, listed in " << ms << " ms" << std::endl;
	UASSERT(!ahead.empty());
	if (const char *n = std::getenv("FAR_AHEAD_MEASURE")) {
		// what making them costs, on one thread: the first and last n of them (coarsest, finest) built
		const Horizon h{ "TF28.dGVycmE", 1, {}, terragen::shippedTuning(), species::preview() };
		const Generator gen(h, atlas, planet::Atlas::HOME);
		const size_t most = std::min<size_t>(std::stoul(n), ahead.size());
		for (const bool finest : { false, true }) {
			const auto t = std::chrono::steady_clock::now();
			for (size_t i = 0; i < most; i++)
				gen.build(ahead[finest ? ahead.size() - 1 - i : i]);
			rawstream << "TestFarAhead: " << (finest ? "finest" : "coarsest") << " "
					  << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count() / most << " ms a tile"
					  << std::endl;
		}
	}
	UASSERT(ahead.size() <= order::FOREHAND_MOST);
	UASSERT(ahead.back().level == order::FOREHAND); // (a 50k planet's level 6 is within the most)
	std::set<std::tuple<s32, s32, s32, s32>> seen;
	for (size_t i = 0; i < ahead.size(); i++) {
		const TileKey &k = ahead[i];
		UASSERT(tiling.within(k));
		UASSERT(seen.insert({ k.level, k.face, k.x, k.z }).second);
		UASSERT(i == 0 || ahead[i - 1].level >= k.level);
	}
	for (const TileKey &k : ahead) {
		if (k.level <= order::FOREHAND)
			continue;
		for (s32 c = 0; c < 4; c++) {
			const TileKey child = Key(k).child(c).tile();
			UASSERT(!tiling.within(child) || seen.count({ child.level, child.face, child.x, child.z }));
		}
	}
}

// What's held (this world's tiles from TileCache::Opts::hold up) stays through a sweep, whatever the cap; the rest goes
void TestFarAhead::testHeldTilesNeverSwept()
{
	const planet::Atlas atlas = planet::Atlas::resident(terragen::Atlas::standard(8192 / (2 * M_PI)));
	const Horizon h{ "TF28.dGVycmE", 1, {}, terragen::shippedTuning(), species::preview() };
	const std::string root = getTestTempDirectory();
	const TileCache cache({ /* root */ root, /* horizon */ h, /* atlas */ atlas, /* body */ planet::Atlas::HOME, /* cap */ 1,
			/* hold */ 4 });
	const auto tile = [](s32 level) {
		Tile t;
		t.key = { level, 0, 0, 0 };
		t.cells.assign((size_t)(TILE + 2) * (TILE + 2), Cell{});
		return t;
	};
	cache.save(tile(4));
	cache.save(tile(3));
	const auto old = stdfs::file_time_type::clock::now() - std::chrono::hours(5);
	for (const auto &e : stdfs::directory_iterator(cache.dir()))
		stdfs::last_write_time(e.path(), old);
	cache.sweep();
	UASSERT(cache.load({ 4, 0, 0, 0 }));
	UASSERT(!cache.load({ 3, 0, 0, 0 }));
}
