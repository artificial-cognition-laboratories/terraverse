// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/system/porting.h"

#include "library/universe/matter/fill/fill.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include "src/engine/build/make/land/terra_column.h"
#include "src/client/world/sim/water/base.h"
#include "src/client/world/sim/water/flow.h"
#include "src/client/world/sim/water/grid.h"
#include "src/client/world/sim/water/parts.h"
#include <cmath>
#include <optional>
#include <random>

/*
	The water a world is generated with (planning/sprint-122-water.md): a
	river's top node holds the sixteenths its surface reaches, so it slopes;
	and a cave by a river is full under the river's water when it's made, so
	nothing fills in front of the player as they come near.
*/
namespace {

const terragen::Atlas::Params ATLAS = terragen::Atlas::standard(8192 / (2 * M_PI));
const s16 WATER_LEVEL = 1;
const content_t STONE = 10, WATER = 11, AIR_ = CONTENT_AIR;

// Made-up block ids: only water and air are looked at
terra::Blocks blocks()
{
	terra::Blocks b;
	content_t next = 100;
	for (terra::BiomeBlocks &bb : b.biomes)
		bb = { next++, next++, next++, CONTENT_IGNORE, 1, 3, 1, 0 };
	b.stone = STONE;
	b.water = WATER;
	b.lava = 13;
	b.placer = 14;
	b.soil = 15;
	for (auto &kinds : b.soils)
		for (content_t &c : kinds)
			c = next++;
	for (content_t &c : b.rock)
		c = next++;
	b.ore[0] = CONTENT_IGNORE;
	for (size_t i = 1; i < std::size(b.ore); i++)
		b.ore[i] = next++;
	return b;
}

struct Land
{
	terragen::World world{ terragen::WorldCode::decode("TF28.dGVycmE") };
	planet::Atlas atlas = planet::Atlas::resident(ATLAS);
	terra::Blocks b = blocks();
	terra::Columns columns{ world, b, WATER_LEVEL, planet::Atlas::HOME };

	// x east from longitude 0, z north from the equator, in blocks
	terra::Column at(s32 x, s32 z) const
	{
		const s32 size = world.code().size, half = size / 2;
		return columns.atPlace(terragen::map::place(terragen::ratio((((x + half) % size) + size) % size, size),
				terragen::ratio(half - z, size)));
	}
	// a grid river's column along a few parallels, wide enough to have banks
	std::optional<std::pair<s32, s32>> river() const
	{
		const s32 size = world.code().size;
		for (s32 z : { size / 16, -size / 16, size / 8, -size / 8, 0 })
			for (s32 x = 0; x < size; x += 3) {
				const terra::Column c = at(x, z);
				const terragen::Ground &g = c.ground;
				if (g.kind == terragen::Water::River && g.river_cell >= 0 && g.river_width >= terragen::toFix(3) &&
						g.water > 2)
					return std::pair{ x, z };
			}
		return std::nullopt;
	}
};

} // namespace

// Each river column's top node is held water with air over it, every node
// under it held too, and its surface's field (sprint 134) stands in that top node
TEST_CASE("Water: a river's top node holds the sixteenths its surface reaches")
{
	const Land land;
	const auto found = land.river();
	CHECK(found);
	int columns = 0, parted = 0;
	for (s32 dz = -24; dz <= 24; dz++)
		for (s32 dx = -24; dx <= 24; dx++) {
			const terra::Column c = land.at(found->first + dx, found->second + dz);
			if (c.ground.kind != terragen::Water::River || c.water <= c.height)
				continue;
			columns++;
			const MapNode top = land.columns.node(c, c.water);
			CHECK((content_t)(top.getContent()) == (content_t)WATER);
			CHECK((top.getParam2() & fill::HELD));
			CHECK(c.ground.surface != terragen::Ground::NONE);
			// (the map's blocks: its water level is what c.water stands over the ground's)
			const float surface = ((double)c.ground.surface / terragen::ONE + (c.water - c.ground.water)) * 16;
			const std::optional<int> in = fill::surface::within(surface, (s16)c.water);
			CHECK((in && *in >= 1 && *in <= 16));
			parted += *in < 16;
			CHECK((content_t)(land.columns.node(c, c.water + 1).getContent()) == (content_t)AIR_);
			for (s32 y = c.height + 1; y < c.water; y++)
				CHECK((land.columns.node(c, y).getParam2() & fill::HELD));
		}
	infostream << "water: " << columns << " river columns, " << parted << " with a top node part full" << std::endl;
	CHECK(columns > 20);
	CHECK(parted > 0);
}

// Under the ground by a river, under its water's level, no cave is air:
// what's carved there is held water, at the river's own level at most
TEST_CASE("Water: a cave by a river is wet when it is made")
{
	const Land land;
	const auto found = land.river();
	CHECK(found);
	int tabled = 0, wet = 0;
	for (s32 dz = -40; dz <= 40; dz += 2)
		for (s32 dx = -40; dx <= 40; dx += 2) {
			const terra::Column c = land.at(found->first + dx, found->second + dz);
			if (c.table == INT32_MIN)
				continue;
			tabled++;
			CHECK(c.table < WATER_LEVEL + c.ground.river_level); // under the river's top node
			for (s32 y = std::min(c.table, c.height); y > c.table - 80; y--) {
				const MapNode n = land.columns.node(c, y);
				CHECK(n.getContent() != AIR_);
				wet += y < c.height && n.getContent() == WATER;
			}
		}
	infostream << "water: " << tabled << " columns by a river, " << wet << " cave nodes under it wet" << std::endl;
	CHECK(tabled > 100);
	CHECK(wet > 0); // (caves there to be wet: else the test shows nothing)
}

namespace {
// Levels round node (x, z) of a field given as a function
template <class F>
liquids::held::Around aroundOf(int x, int z, F level)
{
	liquids::held::Around a;
	for (int dz = -1; dz <= 1; dz++)
		for (int dx = -1; dx <= 1; dx++)
			a[dz + 1][dx + 1] = level(x + dx, z + dz);
	return a;
}
} // namespace

// A river falling 5 sixteenths a node along x, bending along z: wherever two
// nodes touch, their corners there are the same heights, so the water's one
// sheet, never a ledge between nodes
TEST_CASE("Water: held corners of neighbouring water meet")
{
	const auto level = [](int x, int z) { return s32(1000 - 5 * x - 3 * z + ((x * z) & 1)); };
	for (int z = 0; z < 6; z++)
		for (int x = 0; x < 6; x++) {
			const auto here = liquids::held::corners(aroundOf(x, z, level));
			const auto east = liquids::held::corners(aroundOf(x + 1, z, level));
			const auto north = liquids::held::corners(aroundOf(x, z + 1, level));
			CHECK((here[1] == east[0] && here[3] == east[2]));   // the +x edge
			CHECK((here[2] == north[0] && here[3] == north[1])); // the +z edge
			// and the node's own field stands about its level
			CHECK(std::fabs(liquids::held::at(here, 0.5f, 0.5f) - level(x, z)) < 5);
		}
}

// A fall: past x = 3 the river's 2 blocks lower. The nodes either side keep
// their own corners at the lip (a step, drawn as one), not a ramp between
TEST_CASE("Water: a fall stays a step")
{
	const auto level = [](int x, int) { return s32(x <= 3 ? 500 : 500 - 32); };
	const auto above = liquids::held::corners(aroundOf(3, 0, level));
	const auto below = liquids::held::corners(aroundOf(4, 0, level));
	CHECK((above[1] == 500 && above[3] == 500));
	CHECK((below[0] == 468 && below[2] == 468));
	// and with no held water beside it (a bank), a node stands at its own level
	const auto alone = liquids::held::corners(aroundOf(0, 0, [](int x, int z) {
		return x == 0 && z == 0 ? s32(300) : liquids::NONE;
	}));
	for (float c : alone)
		CHECK(c == 300);
}

namespace {
// A grid over a river, its bed at 700: each node's target `level(nx, nz)` (NONE: dry
// ground), running at `flow` (nodes/s), first seen
template <typename Level>
liquids::Grid riverGrid(Level level, std::array<float, 2> flow = {})
{
	liquids::Grid g({ /*res*/ 16, /*nodes*/ 8, /*follow*/ 4, /*scans*/ 4 });
	g.place(v3f(0, 0, 0));
	for (int nz = 0; nz < g.nodes; nz++)
		for (int nx = 0; nx < g.nodes; nx++) {
			const s32 l = level(nx, nz);
			g.targets[nz * g.nodes + nx] = l;
			g.kinds[nz * g.nodes + nx] = l == liquids::NONE ? liquids::Kind::None : liquids::Kind::River;
			g.flows[nz * g.nodes + nx] = flow;
		}
	for (int c = 0; c < g.cols * g.cols; c++) {
		g.floor[c] = 700;
		g.level[c] = 700;
	}
	for (liquids::Tile &t : g.tile) {
		t.known = true;
		t.snap = true;
		t.retarget = true;
	}
	liquids::Base({ /*grid*/ g }).retarget();
	return g;
}

void wakeAll(liquids::Grid &g)
{
	for (int t = 0; t < int(g.tile.size()); t++)
		g.wake(t);
}
} // namespace

// The grid's columns across a sloped river: each stands within a sixteenth
// of the one beside it (a ramp, as the ground's sand), and none past its
// nodes' levels (it's the river's own surface, not a guess beyond it)
TEST_CASE("Water: the grid ramps by sixteenths")
{
	liquids::Grid g = riverGrid([](int nx, int) { return 800 - 5 * nx; });
	int steepest = 0;
	for (int z = 0; z < g.cols; z++)
		for (int x = 0; x + 1 < g.cols; x++) {
			const int c = z * g.cols + x;
			CHECK((g.wet(c) && g.wet(c + 1)));
			steepest = std::max(steepest, std::abs(g.target[c + 1] - g.target[c]));
			CHECK((g.target[c] <= 800 && g.target[c] >= 800 - 5 * g.nodes));
			// first seen, it stands at its target
			CHECK(std::fabs(g.level[c] - g.target[c]) < 1e-4f);
		}
	CHECK((int)steepest == (int)1);
}

// A target moved (a river risen, a level found again as neighbours come in) is
// eased to over frames, never jumped to in one (seen as the level jumping
// about), and the disturbance on it rides along untouched
TEST_CASE("Water: a level eases under its disturbance")
{
	liquids::Grid g = riverGrid([](int, int) { return 800; });
	liquids::Base base({ /*grid*/ g });
	const int c = 5 * g.cols + 5;
	g.eta[c] = 0.25f;
	for (s32 &l : g.targets)
		l = 790;
	for (liquids::Tile &t : g.tile)
		t.retarget = true;
	base.retarget();
	base.ease(1 / 60.0f);
	CHECK(g.target[c] == 790);
	CHECK((g.level[c] < 800 && g.level[c] > 799)); // a frame on: barely moved
	for (int i = 0; i < 600; i++)
		base.ease(1 / 60.0f);
	CHECK(std::fabs(g.level[c] - 790) < 1e-4f);
	CHECK(std::fabs(g.eta[c] - 0.25f) < 1e-6f);
	CHECK(!g.tile[g.tileOf(c)].easing);
}

// A wake beside a bank lower than the river's surface runs along the water,
// never over the bank: the bank isn't wet, so there's no pipe to it
TEST_CASE("Water: a wake never climbs a bank")
{
	liquids::Grid g = riverGrid([](int nx, int) { return nx == 5 ? liquids::NONE : 800; });
	liquids::Flow flow({ /*grid*/ g });
	const int bank = 4 * g.cols + 5 * g.res, c = bank - 1;
	g.floor[bank] = 784; // a block under the river's surface, dry
	g.level[bank] = 784;
	CHECK((!g.wet(bank) && g.wet(c)));
	g.eta[c] = 0.25f;
	g.wake(g.tileOf(c));
	for (int i = 0; i < 100; i++)
		flow.step(flow.dt(), v3f(0, 0, 0));
	CHECK((!g.wet(bank) && g.eta[bank] == 0 && g.depth(bank) == 0));
}

// A splash spreads and dies back to its level, and its tiles fall asleep at rest
TEST_CASE("Water: a disturbance dies and the water sleeps")
{
	liquids::Grid g = riverGrid([](int, int) { return 800; });
	liquids::Flow flow({ /*grid*/ g });
	const int c = 20 * g.cols + 20;
	g.eta[c] = 0.5f;
	g.wake(g.tileOf(c));
	for (int i = 0; i < 1500; i++) // 15 s
		flow.step(flow.dt(), v3f(0, 0, 0));
	for (int k = 0; k < g.cols * g.cols; k++)
		CHECK(g.eta[k] == 0);
	for (const liquids::Tile &t : g.tile)
		CHECK(!t.awake);
}

// A river sloping and running, nothing touching it: it stays exactly as it is
// (its slope at rest drives nothing; there's nothing for the current to carry)
TEST_CASE("Water: a calm river stays still")
{
	liquids::Grid g = riverGrid([](int nx, int) { return 800 - 5 * nx; }, { 0.8f, 0.1f });
	liquids::Flow flow({ /*grid*/ g });
	const std::vector<float> was = g.level;
	wakeAll(g);
	for (int i = 0; i < 300; i++)
		flow.step(flow.dt(), v3f(0, 0, 0));
	for (int k = 0; k < g.cols * g.cols; k++) {
		CHECK(g.eta[k] == 0);
		CHECK(g.level[k] == was[k]);
	}
}

// Noise on every column of a running, sloped river, a sixteenth high at
// most: run on, it only ever shrinks (it was seen to grow, spiking a column
// at a time, while the water was held to the server's in several ways at once)
TEST_CASE("Water: noise only shrinks")
{
	liquids::Grid g = riverGrid([](int nx, int nz) { return 800 - 3 * nx - (nz % 3); }, { 1.2f, -0.4f });
	liquids::Flow flow({ /*grid*/ g });
	std::mt19937 random(122);
	std::uniform_real_distribution<float> noise(-1 / 16.0f, 1 / 16.0f);
	for (float &e : g.eta)
		e = noise(random);
	wakeAll(g);
	float most = 1 / 16.0f;
	for (int second = 0; second < 10; second++) {
		for (int i = 0; i < 100; i++)
			flow.step(flow.dt(), v3f(0, 0, 0));
		float now = 0;
		for (float e : g.eta)
			now = std::max(now, std::fabs(e));
		CHECK(now <= most + 1e-6f);
		most = now;
	}
	CHECK(most < 1 / 256.0f);
}

// A river's rise blended between its map blocks' middles: at a block's middle
// its own, halfway to the next the mean, and a block with no river not counted
TEST_CASE("Water: a rise blends between blocks")
{
	liquids::Rivers rivers;
	rivers[v3s16(0, 0, 0)].rise = 0;
	rivers[v3s16(1, 0, 0)].rise = 8;
	rivers[v3s16(1, 0, 1)].rise = 8;
	CHECK(std::fabs(liquids::riseAt(rivers, v3s16(7, 3, 7))) < 1e-4f); // (by its middle: its own)
	const float edge = liquids::riseAt(rivers, v3s16(15, 3, 7)), across = liquids::riseAt(rivers, v3s16(16, 3, 7));
	CHECK((edge > 0 && edge < 8 && across > edge && across < 8)); // a slope across the edge, not a step
	CHECK(std::fabs(liquids::riseAt(rivers, v3s16(24, 3, 24)) - 8) < 1e-4f);
	// a river crossing a block's floor: the block under counted
	CHECK(std::fabs(liquids::riseAt(rivers, v3s16(24, 16, 8)) - 8) < 1e-4f);
	CHECK(liquids::riseAt(liquids::Rivers{}, v3s16(3, 3, 3)) == 0);
}
