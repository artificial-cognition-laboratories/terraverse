// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"
#include "tests/unit/far_fixtures.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/base/exceptions.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <map>
#include <set>

#include "src/client/views/game/far/land/horizon.h"
#include "src/client/views/game/far/tiles/tilecache.h"
#include "src/client/views/game/far/land/mesh.h"
#include "src/client/views/game/far/bake/palette.h"
#include "src/engine/runtime/state/map/light/light.h"
#include "src/engine/platform/base/constants.h"
#include <algorithm>
#include "src/client/views/game/far/tiles/tiling.h"
#include "src/client/views/game/far/tiles/order.h"
#include "src/engine/build/make/land/atlas_land.h"
#include "src/client/views/game/far/land/terrain.h"
#include "src/client/views/game/far/land/canopy.h"
#include "src/client/views/game/far/land/stands.h"
#include "src/engine/build/make/land/terra_column.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"
#include "src/engine/platform/network/networkpacket.h"
#include "src/engine/platform/network/networkprotocol.h"
#include "src/engine/platform/util/data/pointer.h"

using namespace far;

class TestFar : public TestBase {
public:
	TestFar() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestFar"; }

	void runTests(IGameDef *gamedef);
	void testKeptTileIsTheTile();
	void testKeptTilesAreBounded();
	void testSketchStandsInForTheTile();
	void testBuiltNearestFirstWithStandIns();

	void testPacketRoundTrip();
	void testTilingIsTheAtlas();
	void testTileIsTheAtlasLand();
	void testABodysOwnLand();
	void testNoHolesFromAbove();
	void testNearAndFarForestsAgree();
	void testCanopyIsTheCover();
	void testKeptShapesAreTheShapes();
};

static TestFar g_test_instance;

void TestFar::runTests(IGameDef *gamedef)
{
	TEST(testPacketRoundTrip);
	TEST(testTilingIsTheAtlas);
	TEST(testTileIsTheAtlasLand);
	TEST(testABodysOwnLand);
	TEST(testNoHolesFromAbove);
	TEST(testNearAndFarForestsAgree);
	TEST(testCanopyIsTheCover);
	TEST(testKeptShapesAreTheShapes);
	TEST(testKeptTileIsTheTile);
	TEST(testKeptTilesAreBounded);
	TEST(testSketchStandsInForTheTile);
	TEST(testBuiltNearestFirstWithStandIns);
}

using fixtures::horizon;

void TestFar::testPacketRoundTrip()
{
	Horizon h = horizon();
	NetworkPacket out(TOCLIENT_HORIZON, 0);
	write(out, h);
	// as it travels: the command, then the body
	Buffer<u8> wire = out.oldForgePacket();
	NetworkPacket in;
	in.putRawPacket(*wire, wire.getSize(), 0);
	Horizon r = read(in);
	UASSERT(r.code == h.code && r.water_level == h.water_level);
	UASSERT(r.content.blocks.biomes[3].filler == h.content.blocks.biomes[3].filler);
	UASSERT(r.content.blocks.rock[2] == h.content.blocks.rock[2] && r.content.blocks.soil == h.content.blocks.soil &&
			r.content.blocks.soils[2][3] == h.content.blocks.soils[2][3]);
	UASSERT(r.content.leaf == h.content.leaf);
}

using fixtures::ATLAS;

static double apart(const Tiling::Vec &a, const Tiling::Vec &b)
{
	return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
}

// The tiling's roots are the regions with a surface, each covering its whole
// grid; a tile's cell is the atlas cell it stands for, and its point there is
// that cell's centre (the region's own chart).
void TestFar::testTilingIsTheAtlas()
{
	const terragen::Atlas atlas(ATLAS);
	const Tiling t(atlas);
	// every region with a surface, as squares covering its grid; each root's
	// middle is in its region (on its grid's own part of the planet)
	std::set<s32> regions;
	for (const TileKey &root : t.roots()) {
		const terragen::Atlas::Grid &g = atlas.grids().at(root.face);
		UASSERT(g.region != terragen::Atlas::Region::Core);
		UASSERT(t.within(root));
		regions.insert(root.face);
		const Tiling::Vec m = t.middle(root);
		const terragen::Atlas::Cell owner = atlas.owner({ m.x, m.y + 0, m.z });
		UTEST(owner.region == g.region && owner.index == g.index, "root (%d, %d) of grid %d has its middle in region %d/%d",
				root.x, root.z, root.face, (int)owner.region, owner.index);
	}
	UASSERTEQ(size_t, regions.size(), (size_t)ATLAS.segments + 2); // the segments and the caps
	for (const TileKey key : { TileKey{ 0, 3, 40, t.roots()[0].face }, TileKey{ 0, 1, 2, t.roots().back().face } })
		for (s32 j = 0; j < TILE; j += 7)
			for (s32 i = 0; i < TILE; i += 5) {
				const terragen::Atlas::Cell c = t.cell(key, i, j);
				UASSERT(apart(t.point(key, i, 0, j), atlas.centre(c)) < 1e-6);
			}
}

// A level-0 tile is the game's surface, cell for cell (the near world's hand-over: every cell read, survey.h):
// where the atlas has a cell, its ground is the column terra::AtlasLand builds there and its top block AtlasLand's
// at that layer; where it has none, nothing is drawn.
void TestFar::testTileIsTheAtlasLand()
{
	Horizon h = horizon();
	const planet::Atlas atlas = planet::Atlas::resident(ATLAS);
	Generator gen(h, atlas, planet::Atlas::HOME);
	{
		// (what a coarse tile costs, for the log: the horizon is hundreds of them)
		const Tiling tiling(atlas.body(planet::Atlas::HOME));
		const TileKey root = tiling.roots()[0];
		const u64 from = porting::getTimeMs();
		const int builds = 8;
		for (int k = 0; k < builds; k++)
			gen.build(TileKey{ 3, k, 2, root.face });
		infostream << "far: a level 3 tile takes " << (porting::getTimeMs() - from) / builds << " ms to build" << std::endl;
	}
	terra::AtlasLand::Reader land(gen.land());
	const Tiling t(atlas.body(planet::Atlas::HOME));
	int cells = 0, gaps = 0;
	// a segment's middle, its east edge (cut cells, the gap past the grid), a cap
	const TileKey seg = t.roots()[0], cap = t.roots().back();
	const terragen::Atlas::Grid &g = atlas.body(planet::Atlas::HOME).grids().at(seg.face);
	const s32 east = (s32)((g.high[0] - g.low[0]) / TILE);
	for (const TileKey key : { TileKey{ 0, 2, 40, seg.face }, TileKey{ 0, east, 40, seg.face }, TileKey{ 0, 3, 3, cap.face } }) {
		const Tile tile = gen.build(key);
		for (s32 j = 0; j < TILE; j++)
			for (s32 i = 0; i < TILE; i++) {
				const Cell &c = tile.at(i, j);
				const terragen::Atlas::Cell cell = t.cell(key, i, j);
				UASSERT(c.space == !atlas.body(planet::Atlas::HOME).exists(cell));
				if (c.space) {
					gaps++;
					continue;
				}
				cells++;
				const planet::Atlas::Node n = atlas.node(planet::Atlas::Cell(planet::Atlas::HOME, cell));
				const terra::Column *column = land.column(n);
				UASSERT(column);
				UASSERTEQ(s32, c.ground, column->height);
				const std::optional<MapNode> top = land.node({ n.x, c.ground, n.z });
				if (top) // the ground's own layer can be trimmed where the surface one isn't
					UASSERT(top->getContent() == c.top.getContent());
			}
	}
	UASSERT(cells > 2000 && gaps > 0);
}

// Another body's far view is built from its own world (terragen/worlds.h),
// and asked for a column of the home's tile, refuses.
void TestFar::testABodysOwnLand()
{
	Horizon h = horizon();
	const terragen::WorldCode home = terragen::WorldCode::decode(h.code);
	const std::vector<terragen::BodyWorld> worlds = terragen::bodyWorlds(home, terragen::Atlas::standard(250000));
	std::vector<terragen::Atlas::Params> params;
	for (const terragen::BodyWorld &w : worlds)
		params.push_back(w.atlas);
	planet::Atlas atlas(params);
	atlas.put(0, planet::Atlas::TileId(planet::Atlas::HOME, 0, 0, 0));
	atlas.put(1, planet::Atlas::TileId(1, 0, 0, 0));
	const Generator moon(h, atlas, 1);
	UASSERT(moon.world().code().text == worlds[1].code.text);
	UASSERT(moon.world().code().size == worlds[1].code.size);
	const s32 x = planet::Atlas::ORIGIN + 100, z = planet::Atlas::ORIGIN + 100; // slot 0: the home's
	EXCEPTION_CHECK(std::logic_error, moon.column(x, z));
	moon.column(x + planet::Atlas::SLOT, z); // slot 1: the moon's
	// a viewer of the home alone (the menu's Planetarium) lays out the home:
	// its far view is the world code's, whatever bodies the system has
	const planet::Atlas homeOnly(terragen::Atlas::standard(250000));
	const Generator own(h, homeOnly, planet::Atlas::HOME);
	UASSERT(own.world().code().text == h.code);
	// and asked for another body it can't hold, it says so
	EXCEPTION_CHECK(BaseException, Generator(h, homeOnly, 1));
}

// Every block one grey: the land and the sea merge into strips wherever
// they can (far/mesh.cpp), the worst case for slits between them.
static Palette greyPalette(const Content &content)
{
	Palette p;
	for (content_t id : blocksIn(content)) {
		Palette::Look l{};
		l.face.fill(video::SColorf(0.5f, 0.5f, 0.5f, 1));
		l.tinted.fill(false);
		l.tints = { video::SColorf(1, 1, 1, 1) };
		l.over_black = video::SColorf(0.5f, 0.5f, 0.5f, 1);
		l.clarity = 0;
		p.add(id, l);
	}
	return p;
}

/*
	The planet from above, every tile `drop` levels under the roots: a ray straight down at
	the centre from anywhere must meet the land's mesh. A miss is a hole the
	background shows through (the planetarium's black lines: region seams,
	slits between rows).
*/
static int holesFromAbove(const terragen::Atlas::Params &params, s32 drop)
{
	Horizon h = horizon();
	const planet::Atlas atlas(params);
	const Generator gen(h, atlas, planet::Atlas::HOME);
	const Tiling t(atlas.body(planet::Atlas::HOME));
	const Palette palette = greyPalette(h.content);
	const double radius = t.radius();

	struct Tri
	{
		Tiling::Vec a, b, c;
	};
	// triangles binned by their direction from the centre, on a grid of BIN
	constexpr double BIN = 0.02;
	std::vector<Tri> tris;
	std::map<std::tuple<int, int, int>, std::vector<size_t>> bins;
	auto binOf = [](double v) { return (int)std::floor(v / BIN); };
	auto unit = [](const Tiling::Vec &v) {
		const double l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
		return Tiling::Vec{ v.x / l, v.y / l, v.z / l };
	};

	for (const TileKey &root : t.roots()) {
		const s32 n = 1 << drop;
		for (s32 z = 0; z < n; z++)
			for (s32 x = 0; x < n; x++) {
				const TileKey key{ root.level - drop, root.x * n + x, root.z * n + z, root.face };
				if (!t.within(key))
					continue;
				Mesh m = mesh(gen.build(key), palette);
				t.place(m, key);
				const Tiling::Vec mid = t.middle(key);
				for (const Mesh::Part &part : m.parts) {
					auto at = [&](u16 k) {
						const v3f p = part.vertices[k].Pos / BS;
						return Tiling::Vec{ mid.x + p.X, mid.y + p.Y, mid.z + p.Z };
					};
					for (size_t k = 0; k + 2 < part.indices.size(); k += 3) {
						const Tri tri{ at(part.indices[k]), at(part.indices[k + 1]), at(part.indices[k + 2]) };
						const Tiling::Vec d[3] = { unit(tri.a), unit(tri.b), unit(tri.c) };
						int lo[3], hi[3];
						for (int a = 0; a < 3; a++) {
							auto c = [&](const Tiling::Vec &v) { return a == 0 ? v.x : a == 1 ? v.y : v.z; };
							lo[a] = binOf(std::min({ c(d[0]), c(d[1]), c(d[2]) })) - 1; // a bin round: the triangle bows out between its corners
							hi[a] = binOf(std::max({ c(d[0]), c(d[1]), c(d[2]) })) + 1;
						}
						const size_t index = tris.size();
						tris.push_back(tri);
						for (int bx = lo[0]; bx <= hi[0]; bx++)
							for (int by = lo[1]; by <= hi[1]; by++)
								for (int bz = lo[2]; bz <= hi[2]; bz++)
									bins[{ bx, by, bz }].push_back(index);
					}
				}
			}
	}

	// whether the ray from `o` along `d` crosses the triangle (Möller–Trumbore)
	auto crosses = [](const Tiling::Vec &o, const Tiling::Vec &d, const Tri &tri) {
		const Tiling::Vec e1{ tri.b.x - tri.a.x, tri.b.y - tri.a.y, tri.b.z - tri.a.z },
				e2{ tri.c.x - tri.a.x, tri.c.y - tri.a.y, tri.c.z - tri.a.z };
		const Tiling::Vec p{ d.y * e2.z - d.z * e2.y, d.z * e2.x - d.x * e2.z, d.x * e2.y - d.y * e2.x };
		const double det = e1.x * p.x + e1.y * p.y + e1.z * p.z;
		if (std::fabs(det) < 1e-12)
			return false;
		const Tiling::Vec s{ o.x - tri.a.x, o.y - tri.a.y, o.z - tri.a.z };
		const double u = (s.x * p.x + s.y * p.y + s.z * p.z) / det;
		if (u < 0 || u > 1)
			return false;
		const Tiling::Vec q{ s.y * e1.z - s.z * e1.y, s.z * e1.x - s.x * e1.z, s.x * e1.y - s.y * e1.x };
		const double v = (d.x * q.x + d.y * q.y + d.z * q.z) / det;
		if (v < 0 || u + v > 1)
			return false;
		return (e2.x * q.x + e2.y * q.y + e2.z * q.z) / det > 0;
	};

	// Rays on a Fibonacci sphere at the sea: straight down, and slanting 40°
	// (a slit between faces shows only from the side). Each from well
	// outside the land; it must meet a triangle.
	const int RAYS = 40000;
	int holes = 0;
	for (int r = 0; r < RAYS; r++) {
		const double y = 1 - 2 * (r + 0.5) / RAYS, ring = std::sqrt(1 - y * y), a = r * M_PI * (3 - std::sqrt(5.0));
		const Tiling::Vec up{ ring * std::cos(a), y, ring * std::sin(a) };
		// a direction along the ground, turning ray to ray
		Tiling::Vec side{ -up.z, 0, up.x };
		if (std::fabs(ring) < 1e-6)
			side = { 1, 0, 0 };
		side = unit(side);
		const Tiling::Vec north{ up.y * side.z - up.z * side.y, up.z * side.x - up.x * side.z, up.x * side.y - up.y * side.x };
		const double turn = r * 2.399963;
		const Tiling::Vec along{ side.x * std::cos(turn) + north.x * std::sin(turn), side.y * std::cos(turn) + north.y * std::sin(turn),
			side.z * std::cos(turn) + north.z * std::sin(turn) };
		const double slant = (r % 2) ? 40 * M_PI / 180 : 0;
		const Tiling::Vec d{ -up.x * std::cos(slant) + along.x * std::sin(slant), -up.y * std::cos(slant) + along.y * std::sin(slant),
			-up.z * std::cos(slant) + along.z * std::sin(slant) };
		const Tiling::Vec at{ up.x * radius, up.y * radius, up.z * radius };
		const double back = 400; // blocks: above any land and its trees
		const Tiling::Vec o{ at.x - d.x * back, at.y - d.y * back, at.z - d.z * back };
		// the bins the ray passes through, from its start to under the sea
		std::set<std::tuple<int, int, int>> passed;
		for (double along = 0; along <= back + 100; along += BIN * radius / 2) {
			const Tiling::Vec p{ o.x + d.x * along, o.y + d.y * along, o.z + d.z * along };
			const Tiling::Vec u = unit(p);
			passed.insert({ binOf(u.x), binOf(u.y), binOf(u.z) });
		}
		bool hit = false;
		for (const auto &key : passed) {
			const auto bin = bins.find(key);
			if (bin != bins.end())
				for (size_t k : bin->second)
					if ((hit = crosses(o, d, tris[k])))
						break;
			if (hit)
				break;
		}
		if (!hit) {
			if (holes < 12) {
				const terragen::Atlas::Cell c = t.atlas().owner({ at.x, at.y, at.z });
				printf("  hole at lat %.2f lon %.2f, %s (region %d/%d, cell %lld %lld)\n", std::asin(y) * 180 / M_PI,
						std::atan2(up.z, up.x) * 180 / M_PI, slant > 0 ? "slanting" : "straight down", (int)c.region,
						c.index, (long long)c.i, (long long)c.j);
			}
			holes++;
		}
	}
	printf("  radius %.0f, %d levels under the roots: %zu triangles, %d of %d rays through a hole\n", radius, drop,
			tris.size(), holes, RAYS);
	return holes;
}

void TestFar::testNoHolesFromAbove()
{
	set_light_curve(1.0f);
	// the coarsest tiles, where the seams' gaps were widest, and finer; a large planet's
	for (const auto &[params, drop] : { std::pair{ ATLAS, 0 }, std::pair{ ATLAS, 1 },
				 std::pair{ terragen::Atlas::standard(250000), 0 } })
		UTEST(holesFromAbove(params, drop) == 0, "radius %.0f, %d levels down: rays from above find holes",
				params.radius, drop);
}

static bool same(const MapNode &a, const MapNode &b) { return a.param0 == b.param0 && a.param1 == b.param1 && a.param2 == b.param2; }

// Sprint 110: a far tile kept on disk reads back as the tile built, cell for
// cell; a world with another horizon keeps its own (and reads none of these)
void TestFar::testKeptTileIsTheTile()
{
	Horizon h = horizon();
	const planet::Atlas atlas = planet::Atlas::resident(ATLAS);
	const Generator gen(h, atlas, planet::Atlas::HOME);
	const Tiling tiling(atlas.body(planet::Atlas::HOME));
	const std::string root = getTestTempDirectory();
	const TileCache cache({ /* root */ root, /* horizon */ h, /* atlas */ atlas, /* body */ planet::Atlas::HOME });
	const TileKey key = tiling.roots()[0];
	UASSERT(!cache.load(key));
	const Tile built = gen.build(key);
	cache.save(built);
	const std::optional<Tile> kept = cache.load(key);
	UASSERT(kept && kept->cells.size() == built.cells.size());
	for (size_t i = 0; i < built.cells.size(); i++) {
		const Cell &a = built.cells[i], &b = kept->cells[i];
		UASSERT(a.space == b.space && a.ground == b.ground && same(a.top, b.top) && a.top_end == b.top_end &&
				a.filler_end == b.filler_end && same(a.filler, b.filler) && same(a.rock, b.rock) && a.water == b.water &&
				same(a.liquid, b.liquid) && a.canopy_share == b.canopy_share && a.leaf == b.leaf &&
				a.undergrowth == b.undergrowth && a.undergrowth_share == b.undergrowth_share);
	}
	UASSERT(kept->plants.size() == built.plants.size());
	for (size_t i = 0; i < built.plants.size(); i++) {
		const PlantVoxel &a = built.plants[i], &b = kept->plants[i];
		UASSERT(a.i == b.i && a.j == b.j && a.y == b.y && a.colour == b.colour && a.of == b.of);
	}
	Horizon other = h;
	other.water_level++;
	const TileCache elsewhere({ /* root */ root, /* horizon */ other, /* atlas */ atlas, /* body */ planet::Atlas::HOME });
	UASSERT(!elsewhere.load(key));
	UASSERT(cache.load(key)); // (and making it kept these)
}

// Sprint 110: a root's sketch has the tile's shape (the same cells are space)
// and stands near its ground, in well under the time
void TestFar::testSketchStandsInForTheTile()
{
	Horizon h = horizon();
	const planet::Atlas atlas = planet::Atlas::resident(ATLAS);
	const Generator gen(h, atlas, planet::Atlas::HOME);
	const Tiling tiling(atlas.body(planet::Atlas::HOME));
	const std::vector<TileKey> &roots = tiling.roots();
	double built_s = 0, sketched_s = 0;
	int64_t off = 0, cells = 0;
	for (size_t k = 0; k < roots.size(); k += roots.size() / 8) {
		auto start = std::chrono::steady_clock::now();
		const Tile built = gen.build(roots[k]);
		built_s += std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
		start = std::chrono::steady_clock::now();
		const Tile sketch = gen.sketch(roots[k]);
		sketched_s += std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
		for (s32 j = -1; j <= TILE; j++)
			for (s32 i = -1; i <= TILE; i++) {
				UASSERTEQ(bool, sketch.at(i, j).space, built.at(i, j).space);
				if (built.at(i, j).space)
					continue;
				off += std::abs(sketch.at(i, j).ground - built.at(i, j).ground);
				cells++;
			}
	}
	infostream << "far sketch: " << sketched_s << " s against " << built_s << " s, " << (double)off / cells
			<< " blocks off on average" << std::endl;
	UASSERT(cells > 0);
	UASSERT(sketched_s < built_s * 0.6);
}

// Sprint 110: kept tiles are swept under their cap, the least recently used
// first, a read counting as a use
void TestFar::testKeptTilesAreBounded()
{
	namespace fs = std::filesystem;
	Horizon h = horizon();
	const planet::Atlas atlas = planet::Atlas::resident(ATLAS);
	const Generator gen(h, atlas, planet::Atlas::HOME);
	const Tiling tiling(atlas.body(planet::Atlas::HOME));
	const std::string root = getTestTempDirectory() + DIR_DELIM + "bounded";
	const std::vector<TileKey> &roots = tiling.roots();
	UASSERT(roots.size() >= 3);
	std::vector<Tile> tiles;
	for (int k = 0; k < 3; k++)
		tiles.push_back(gen.build(roots[k]));
	const auto fileOf = [&](int i) {
		const std::string name = std::to_string(roots[i].level) + "_" + std::to_string(roots[i].face) + "_" +
				std::to_string(roots[i].x) + "_" + std::to_string(roots[i].z) + ".tile";
		for (const auto &e : fs::recursive_directory_iterator(root))
			if (e.path().filename().string() == name)
				return e.path();
		return fs::path();
	};
	uintmax_t bytes[3];
	{
		const TileCache sizing({ /* root */ root, /* horizon */ h, /* atlas */ atlas, /* body */ planet::Atlas::HOME });
		for (int k = 0; k < 3; k++) {
			sizing.save(tiles[k]);
			bytes[k] = fs::file_size(fileOf(k));
		}
	}
	// swept to nine tenths of the cap: room for the first and third, not all three
	const TileCache cache({ /* root */ root, /* horizon */ h, /* atlas */ atlas, /* body */ planet::Atlas::HOME, /* cap */ (bytes[0] + bytes[2]) * 10 / 9 + 10 });
	// used an hour apart, the first longest ago; then the first read: used now
	const auto now = fs::file_time_type::clock::now();
	for (int k = 0; k < 3; k++)
		fs::last_write_time(fileOf(k), now - std::chrono::hours(3 - k));
	UASSERT(cache.load(roots[0]));
	cache.sweep();
	UASSERT(cache.load(roots[0]));
	UASSERT(!cache.load(roots[1])); // the least recently used, gone
	UASSERT(cache.load(roots[2]));
}


// A forest from afar is the trees standing there: the finest tile its trees stamped (Stands) and the next coarser one
// its canopy (canopy.h: a cell under crowns as often as they cover its ground) cover as much of the same ground, give
// or take, wherever there's a forest.
void TestFar::testNearAndFarForestsAgree()
{
	const Horizon h = horizon();
	const planet::Atlas atlas = planet::Atlas::resident(ATLAS);
	const Generator gen(h, atlas, planet::Atlas::HOME);
	const Tiling tiling(atlas.body(planet::Atlas::HOME));
	const TileKey root = tiling.roots()[0];
	// a cell's crowns: all of it under leaf voxels (each plant's, or a canopy's: canopy.h), else as much as their
	// shade covers
	const auto covered = [](const Cell &c) { return c.space ? 0.f : (float)c.canopy_share / 255.f; };
	const auto leaved = [](const Tile &t) {
		std::set<std::pair<s32, s32>> out;
		for (const PlantVoxel &v : t.plants)
			if (v.of == PlantVoxel::Of::Crown)
				out.insert({ v.i, v.j });
		return out;
	};
	int forests = 0;
	for (s32 z = 0; z < 24 && forests < 3; z++)
		for (s32 x = 0; x < 24 && forests < 3; x++) {
			// each quarter of a coarse tile, and the stamped tile under it: only where there's a forest (found by the
			// coarse one, cheap; the stamped one reads every column)
			const TileKey coarse{ Stands::STAMPED + 1, x, z, root.face };
			const Tile far = gen.build(coarse);
			const std::set<std::pair<s32, s32>> averaged = leaved(far);
			for (int q = 0; q < 4 && forests < 3; q++) {
				const s32 qi = (q & 1) * TILE / 2, qj = (q >> 1) * TILE / 2;
				float coarse_cover = 0;
				for (s32 j = qj; j < qj + TILE / 2; j++)
					for (s32 i = qi; i < qi + TILE / 2; i++)
						coarse_cover += averaged.count({ i, j }) ? 1.f : covered(far.at(i, j));
				coarse_cover /= (TILE / 2) * (TILE / 2);
				if (coarse_cover < 0.05f)
					continue;
				const s32 fx = x * 2 + (q & 1), fz = z * 2 + (q >> 1);
				const Tile near = gen.build(TileKey{ Stands::STAMPED, fx, fz, root.face });
				float fine_cover = 0;
				const std::set<std::pair<s32, s32>> leaves = leaved(near);
				for (s32 j = 0; j < TILE; j++)
					for (s32 i = 0; i < TILE; i++)
						fine_cover += leaves.count({ i, j }) ? 1.f : covered(near.at(i, j));
				fine_cover /= TILE * TILE;
				infostream << "far: forest at (" << fx << ", " << fz << "): stamped " << fine_cover << ", averaged "
						   << coarse_cover << std::endl;
				forests++;
				UTEST(std::fabs(fine_cover - coarse_cover) < 0.3f, "tile (%d, %d): its trees cover %.2f of it, its average %.2f",
						fx, fz, fine_cover, coarse_cover);
			}
		}
	UASSERT(forests > 0); // (else no forest in the tiles looked at: nothing compared)
}

// Sprint 153: a forest where its trees are narrower than a cell is cells under a canopy as often as crowns cover the
// ground (canopy.h), its voxels over the ground's and up to its top; a cell far wider than a tree is tall is a shade
// of its ground instead; and a cell rolls as every level's cell starting at its first block does
void TestFar::testCanopyIsTheCover()
{
	const terragen::Atlas::Cell corner{ terragen::Atlas::Region::Segment, 3, 1000, 2000, 0 };
	for (const float covered : { 0.1f, 0.45f, 0.8f }) {
		int canopies = 0;
		const int n = 20000;
		for (int k = 0; k < n; k++) {
			terragen::Atlas::Cell c = corner;
			c.i += k * 8;
			const canopy::Seen seen = canopy::of(64, 3, 9, covered, 8, canopy::rollOf(c));
			UASSERT(seen.shade == 0);
			if (!seen.voxels())
				continue;
			canopies++;
			UASSERT(seen.from >= 64 && seen.to >= seen.from && seen.from % 8 == 0 && seen.to % 8 == 0);
			UASSERT(seen.to + 8 - 0.5f >= 64 + 1 + 9 + 0.5f - 4); // (its top the layer's, to the nearest voxel)
		}
		UTEST(std::fabs((float)canopies / n - covered) < 0.02f, "covered %.2f: a canopy on %.3f of cells", covered,
				(float)canopies / n);
	}
	// a 32-block cell over a 10-block forest: a shade, not a voxel three times its height
	const canopy::Seen wide = canopy::of(64, 3, 9, 0.6f, 32, 0.1f);
	UASSERT(!wide.voxels() && wide.shade == 0.6f);
	// the same first block, the same roll, whatever the level; another block, another
	terragen::Atlas::Cell other = corner;
	other.j += 1;
	UASSERT(canopy::rollOf(corner) == canopy::rollOf(terragen::Atlas::Cell(corner)));
	UASSERT(canopy::rollOf(corner) != canopy::rollOf(other));
}

// A plant's shape kept between sessions (beside the kept tiles) is the shape made: a wood's tile built by a world
// model that keeps them, and again by one that reads them back, has the same plants, and in less time.
void TestFar::testKeptShapesAreTheShapes()
{
	const Horizon h = horizon();
	const planet::Atlas atlas = planet::Atlas::resident(ATLAS);
	const std::string shapes = getTestTempDirectory() + DIR_DELIM "shapes";
	const Tiling tiling(atlas.body(planet::Atlas::HOME));
	// the wood testNearAndFarForestsAgree finds: the first root's stamped tile under its level-3 (0, 8)
	const TileKey wood{ Stands::STAMPED, 0, 16, tiling.roots()[0].face };
	u64 from = porting::getTimeMs();
	const Tile made = Generator(h, atlas, planet::Atlas::HOME, shapes).build(wood);
	const u64 making = porting::getTimeMs() - from;
	from = porting::getTimeMs();
	const Tile read = Generator(h, atlas, planet::Atlas::HOME, shapes).build(wood);
	const u64 reading = porting::getTimeMs() - from;
	infostream << "far: a wood's tile, its plants made " << making << " ms, kept " << reading << " ms" << std::endl;
	UASSERT(!made.plants.empty());
	UASSERT(read.plants.size() == made.plants.size());
	for (size_t i = 0; i < made.plants.size(); i++) {
		const PlantVoxel &a = made.plants[i], &b = read.plants[i];
		UASSERT(a.i == b.i && a.j == b.j && a.y == b.y && a.colour == b.colour && a.of == b.of);
	}
	UASSERT(reading < making);
}

// The game's far view builds the land beside the eye first, and before each tile the
// ancestors (order::STANDS) that stand in over its hole; what's built isn't asked again.
// The Planetarium's (any stand-in) keeps its order, sorted.
void TestFar::testBuiltNearestFirstWithStandIns()
{
	const terragen::Atlas atlas(ATLAS);
	const Tiling t(atlas);
	const TileKey root = t.roots()[0];
	const TileKey near{ 0, 40, 40, root.face }, far{ 4, 1, 1, root.face };
	const TileKey grandparent{ 2, 10, 10, root.face }; // (built: never asked again)
	const std::vector<std::pair<float, TileKey>> want{ { 5000, far }, { 10, near }, { -2, root } };
	const auto ready = [&](const TileKey &k) { return k == grandparent; };
	Eye game{};
	game.stand_in = 4;
	const auto order = order::of(want, t, game, ready);
	std::vector<TileKey> keys;
	for (const auto &[priority, key] : order)
		keys.push_back(key);
	// each tile's unbuilt ancestors, order::STANDS of them (none: 0, sprint 147), coarsest first, just before it
	const auto with = [&](std::vector<TileKey> &out, const TileKey &k) {
		std::vector<TileKey> up;
		TileKey a = k;
		for (int i = 1; i <= order::STANDS && a.level < t.top(k.face); i++) {
			a = { a.level + 1, a.x >> 1, a.z >> 1, a.face };
			if (!ready(a))
				up.push_back(a);
		}
		out.insert(out.end(), up.rbegin(), up.rend());
		out.push_back(k);
	};
	std::vector<TileKey> expected{ root };
	with(expected, near);
	with(expected, far);
	UASSERT(keys == expected);
	// any stand-in: as wanted, sorted
	Eye planetarium{};
	planetarium.stand_in = 0;
	const auto plain = order::of(want, t, planetarium, ready);
	UASSERT(plain.size() == 3 && plain[0].second == root && plain[1].second == near && plain[2].second == far);
}
