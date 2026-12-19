// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"
#include "tests/unit/far_fixtures.h"

#include "src/client/views/game/far/land/stands.h"
#include "src/client/views/game/far/tiles/tilecache.h"
#include "src/client/views/game/far/tiles/tiling.h"
#include "src/engine/platform/system/filesys.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"

using namespace far;

/*
	A release keeps its far tiles, and their plants' shapes, by FAR_FORMAT and the world alone (sprint 151), so a tile
	built by one release is read by the next. That's only right while what a tile holds doesn't change: this pins the
	tiles a small planet builds to FAR_FORMAT. A change that fails it shows in tiles, so FAR_FORMAT goes up and the
	pin with it, in the same change.
*/
class TestFarFormat : public TestBase {
public:
	TestFarFormat() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestFarFormat"; }

	void runTests(IGameDef *gamedef);

	void testTilesAreTheFormats();
};

static TestFarFormat g_test_instance;

void TestFarFormat::runTests(IGameDef *gamedef)
{
	TEST(testTilesAreTheFormats);
}

namespace {

// What FAR_FORMAT builds: its number and the hash of the tiles below
struct Pin
{
	int format;
	u64 hash;
};
constexpr Pin PIN{ 11, 0x80505262b5764f69ull };

struct Hash
{
	u64 h = 1469598103934665603ull;
	template <typename T>
	void add(T v)
	{
		const unsigned char *b = (const unsigned char *)&v;
		for (size_t k = 0; k < sizeof v; k++)
			h = (h ^ b[k]) * 1099511628211ull;
	}
	void node(const MapNode &n) { add(n.param0), add(n.param1), add(n.param2); }
};

void hash(Hash &h, const Tile &t);

} // namespace

void TestFarFormat::testTilesAreTheFormats()
{
	const Horizon h = fixtures::horizon();
	const planet::Atlas atlas = planet::Atlas::resident(fixtures::ATLAS);
	const std::string shapes = getTestTempDirectory() + DIR_DELIM "format-shapes";
	fs::RecursiveDelete(shapes);
	const Generator gen(h, atlas, planet::Atlas::HOME, shapes);
	const Tiling tiling(atlas.body(planet::Atlas::HOME));
	const s32 face = tiling.roots()[0].face;
	// a wood's stamped tile (TestFar's), the hand-over's, a surveyed one, a coarse one, and a sketch
	Hash all;
	for (const TileKey &key : { TileKey{ Stands::STAMPED, 0, 16, face }, TileKey{ 0, 2, 64, face }, TileKey{ 1, 1, 32, face },
				 TileKey{ 3, 0, 8, face }, TileKey{ 5, 0, 2, face } })
		hash(all, gen.build(key));
	hash(all, gen.sketch(TileKey{ 2, 0, 16, face }));
	infostream << "TestFarFormat: FAR_FORMAT " << FAR_FORMAT << " builds tiles hashing 0x" << std::hex << all.h << std::dec << std::endl;
	UASSERTEQ(int, FAR_FORMAT, PIN.format); // (FAR_FORMAT bumped: pin what it builds, below)
	UASSERTEQ(u64, all.h, PIN.hash);        // (tiles changed: bump FAR_FORMAT and pin them)
}

namespace {

void hash(Hash &h, const Tile &t)
{
	for (const Cell &c : t.cells) {
		h.add(c.space);
		if (c.space)
			continue;
		h.add(c.ground), h.add(c.rise), h.add(c.top_end), h.add(c.filler_end), h.add(c.water);
		h.node(c.top), h.node(c.filler), h.node(c.rock), h.node(c.liquid);
		h.add(c.undergrowth), h.add(c.undergrowth_share), h.add(c.canopy_share), h.add(c.leaf);
	}
	h.add((u64)t.plants.size());
	for (const PlantVoxel &p : t.plants)
		h.add(p.i), h.add(p.j), h.add(p.y), h.add(p.colour), h.add((u8)p.of);
}

} // namespace
