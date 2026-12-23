// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// terragen end to end (was tests/checks/terragen.sh, its probe and terragen's tools/predict.cpp), on the engine's
// world alone: a world made by the terra generator, a grid of columns read from its map, each against terragen in
// this same process. Every surface height and top block agrees, the rock 20 down, the water; what the world model
// says there (calendar, sun, climate) agrees with terragen's own for the clock read; the weather is sane and near
// the climate; and what it does to a column's top (snow, ice) is what that weather would.
#include "tests/game/check.h"
#include "tests/game/atlas.h"

#include "library/universe/space/system/system.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include "src/engine/engine.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/itemgroup.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include <algorithm>
#include <cmath>
#include <chrono>
#include <map>
#include <thread>

using game_test::TestWorld;
namespace atlas = game_test::atlas;
namespace worlds = game_test::worlds;
using namespace terragen;

namespace {

const char *const CODE = "TF30.dGVycmE";
constexpr int WATER_LEVEL = 1; // the engine's default
constexpr int NONE = -9999;    // no water

double real(fix v) { return (double)v / ONE; }
double degrees(fix radians) { return real(radians) * 180.0 / M_PI; }

// The places to look: a grid of latitudes and longitudes, the poles too; the centres of some river and lake cells
// (a river runs through its cell's centre); a couple of active volcanoes, the crater and a flank half its radius north.
std::vector<Place> places(const World &w);

// What terragen says a column is: its surface, water, kind and biome; the block 20 below the surface (the rock, ore
// or cave its geology decided there); and under a river or lake, the block its bed's top is.
struct Predicted
{
	int terrain, water;
	Water kind;
	Biome biome;
	std::string deep, bed_top;
	std::string top; // the column's soil at its top, under what grows there
};
Predicted predict(const World &w, const Place &at);

// What the map holds in a column: its solid surface (past small plants, cactus and what's lying about, which stand
// on it), that block, its water surface, and the block 20 below the surface.
struct Found
{
	std::optional<int> ground;
	std::string top, deep;
	int water;
};
Found column(TestWorld &world, v3s16 p);

// Each biome's top block (assets/world/biomes.json) where it names its own; elsewhere the column's soil (predict()),
// under what grows on it and laid as the biome says (sprint 194). A bed under rivers and lakes, the column's soil
// kind unless the biome names its own.
const std::map<std::string, std::string> TOP = { { "rock", "stone" }, { "snow", "snow" }, { "regolith", "regolith" },
	{ "mare", "mare_regolith" }, { "dust", "rust_dust" }, { "sulfur", "sulfur_crust" } };
const std::map<std::string, std::string> BED = { { "regolith", "regolith" }, { "mare", "mare_regolith" }, { "dust", "rust_dust" },
	{ "sulfur", "sulfur_crust" } };
const std::map<std::string, std::string> COVER = { { "savanna", "dry_grass" }, { "mediterranean", "dry_grass" },
	{ "grassland", "grass" }, { "forest", "grass" }, { "jungle", "grass" }, { "taiga", "grass" }, { "monsoon", "grass" },
	{ "floodplain", "grass" }, { "tundra", "tundra" }, { "saltflat", "salt_crust" } };
const std::map<std::string, int> LAID = { { "deep", SOIL_STONY - 1 }, { "seaice", SOIL_STONY - 1 }, { "ocean", 0 },
	{ "beach", 0 }, { "desert", 0 }, { "saltflat", 0 } }; // laid as gravel or sand: its stoniness

bool tree(const std::string &node)
{
	for (const char *t : { "log", "leaves", "needles", "core:plant_" })
		if (node.find(t) != std::string::npos)
			return true;
	return false;
}

} // namespace

TEST_CASE("terragen end to end: each column the generator made is terragen's, and the world model says what it does")
{
	TestWorld world = TestWorld::boot({ .world = worlds::Planet{ .code = CODE } });
	engine::World &w = world.world();
	const World model(WorldCode::decode(CODE));
	const std::vector<Place> dirs = places(model);
	REQUIRE(dirs.size() > 30);
	// once the world's weather is open (a new world's settles on a worker as it starts): what's read reads it
	const auto onMap = [&](const Place &d) {
		const double x = (double)d.x, y = (double)d.y, z = (double)d.z;
		return *atlas::node(w, std::atan2(y, std::sqrt(x * x + z * z)), std::atan2(z, x), 0);
	};
	const v3s16 first = onMap(dirs.front());
	// (it settles a year of weather on a worker: seconds of the machine's time, not the world's)
	for (int tries = 0; !terraWeather(w, v3f(first.X, 1, first.Z)); tries++) {
		REQUIRE(tries < 1200); // two minutes
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}

	std::map<std::string, int> kinds;
	int weathered = 0, acted = 0;
	std::map<std::string, int> actions;
	for (size_t i = 0; i < dirs.size(); i++) {
		const v3s16 p = onMap(dirs[i]);
		// the node's own place, near the asked-for one, not on it (a node is a block across): that's what's predicted
		const std::optional<TerraPlace> place = terraPlace(w, intToFloat(p, 1));
		REQUIRE(place);
		const Place at((int32_t)place->x, (int32_t)place->y, (int32_t)place->z);
		const Predicted want = predict(model, at);
		static const char *const KINDS[] = { "dry", "sea", "lake", "river", "lava" };
		const std::string kind = KINDS[(int)want.kind], biome = BIOME_NAMES[(int)want.biome];
		kinds[kind]++;
		CAPTURE(i);
		CAPTURE(p);
		CAPTURE(kind);
		CAPTURE(biome);
		world.load(v3s16(p.X, -160, p.Z), v3s16(p.X, 260, p.Z));
		const Found got = column(world, p);
		CAPTURE(got.top);

		// the ground and its top
		std::vector<std::string> expect;
		if (kind == "lava")
			; // a crater's floor: whatever the rim's rock is
		else if ((kind == "river" || kind == "lake") && want.water > want.terrain)
			expect = { BED.count(biome) ? "core:" + BED.at(biome) : want.bed_top, "core:placer_gravel" };
		else if (biome != "rock") // (bare peaks: the bedrock shows)
			expect = { TOP.count(biome) ? "core:" + TOP.at(biome) : want.top };
		const bool planted = tree(got.top);
		if (!planted) {
			CHECK(got.ground == std::optional<int>(want.terrain));
			if (got.ground == want.terrain && !expect.empty())
				CHECK(std::find(expect.begin(), expect.end(), got.top) != expect.end());
			// where a river steps down, flowing water runs a block over the stretch below (a rapid)
			const bool rapid = kind == "river" && got.water == want.water + 1;
			if (!rapid)
				CHECK(got.water == want.water);
			// a storage column runs straight down its region's grid: beside a seam between regions, 20 down can be no
			// cell at all (seam), nothing to compare
			if (got.ground == want.terrain && got.deep != "core:seam") {
				const NodeDefManager *ndef = world.world().defs.ndef();
				const std::string deep = want.deep.rfind("mapgen_", 0) == 0 ? ndef->get(ndef->getId(want.deep)).name : want.deep;
				CHECK(got.deep == deep);
			}
		}

		// what the world model says, against terragen's own for the clock it reads
		const v3f pos(p.X, 0, p.Z);
		const TerraSun sun = *terraSun(w, pos);
		const TerraClimate climate = terraClimate(w, pos);
		const TerraCalendar said = terraCalendar(w);
		const u32 day_count = w.env->getDayCount();
		const double tod = (double)w.env->getTimeOfDayF();
		{
			const Calendar c = calendar(model.code().year, day_count, (fix)((float)tod * ONE));
			// the sun and the warmth by the place's own hour: its longitude's on from longitude 0's (the engine's
			// clockAt, a day of 24 hours)
			const Dir way = at.dir();
			const double local = std::atan2((double)way.z, (double)way.x) / (2 * M_PI) + tod;
			const fix hour = (fix)((local - std::floor(local)) * ONE);
			const fix latitude = latitudeOf(at.dir());
			const fix decl = declination(model.code().tilt, c.date);
			const Column col = model.column(at, model.sunlight(at, c.date));
			const Ground gr = model.ground(at, model.sunlight(at, std::nullopt));
			std::string province = PROVINCE_NAMES[(int)model.strata(at, gr).province];
			CHECK(said.year == (u32)c.year + 1);
			CHECK(said.day == (u32)c.day + 1);
			CHECK(said.date == doctest::Approx(real(c.date)).epsilon(1e-6));
			CHECK(sun.latitude == doctest::Approx(degrees(latitude)).epsilon(1e-6));
			CHECK(sun.declination == doctest::Approx(degrees(decl)).epsilon(1e-6));
			CHECK(sun.elevation == doctest::Approx(degrees(elevation(latitude, decl, hour))).epsilon(1e-5));
			CHECK(sun.daylight == doctest::Approx(real(dayShare(latitude, decl))).epsilon(1e-6));
			CHECK(std::string(sun.season) == SEASON_NAMES[(int)season(c.date, latitude)]);
			CHECK(climate.biome == BIOME_NAMES[(int)col.biome]);
			CHECK(climate.temperature == doctest::Approx(real(model.temperature(at, c.date, hour))).epsilon(1e-5));
			CHECK(terraProvince(w, pos) == province);
		}

		// the weather: sane air, near the climate. Near: its seasons lag the sun (land a month, sea two) while
		// terragen's climate doesn't, so just after a polar summer the air runs up to ~half that season's swing above
		// it (±50 K at 75°); nearer the pole the swing is wider still
		const TerraWeather air = *terraWeather(w, v3f(p.X, std::max(got.ground.value_or(0), 1), p.Z));
		const double t = air.sample.temperature - 273.15, hpa = air.sample.pressure / 100;
		const double near = std::fabs(sun.latitude) > 80 ? 35 : 25;
		weathered++;
		CHECK(std::isfinite(t));
		CHECK(std::fabs(t - climate.temperature) <= near);
		CHECK(air.sample.precipitation >= 0);
		CHECK(hpa > 500);
		CHECK(hpa < 1100);
		CHECK(air.sample.cloud >= 0);
		CHECK(air.sample.cloud <= 1);

		// what that weather does to the top of the column (snow, ice), applied
		std::optional<v3s16> top;
		if (got.water != NONE)
			top = v3s16(p.X, got.water, p.Z);
		else if (got.ground)
			top = v3s16(p.X, *got.ground, p.Z);
		if (!top)
			continue;
		const std::string before = world.node(*top);
		const TerraWeather here = *terraWeather(w, intToFloat(*top, 1));
		std::string action;
		{
			std::lock_guard<std::mutex> lock(w.lock);
			action = terraWeatherAct(w, *top);
		}
		const std::string now = world.node(action == "snow" ? *top + v3s16(0, 1, 0) : *top);
		const double th = here.sample.temperature - 273.15;
		CAPTURE(action);
		CAPTURE(before);
		CAPTURE(th);
		acted++;
		actions[action.empty() ? "none" : action]++;
		static const std::map<std::string, std::string> LEAVES = {
			{ "freeze", "core:lake_ice" }, { "snow", "core:snow_cover" }, { "thaw", "core:water_source" }, { "melt", "air" } };
		if (LEAVES.count(action))
			CHECK(now == LEAVES.at(action));
		if (before == "core:water_source" && th < -3)
			CHECK(action == "freeze");
		if (action == "snow")
			CHECK((here.sample.snow && here.sample.precipitation > 0.05)); // snow settles only where it's falling
	}
	CHECK(weathered > 0);
	CHECK(acted > 0);
	MESSAGE(kinds.size(), " kinds of column; ", acted, " tops the weather acted on");
}

namespace {

std::vector<Place> places(const World &w)
{
	const Grid &g = w.grid();
	const Sphere &sphere = gridSphere();
	std::vector<Dir> points;
	for (int i = -2; i <= 2; i++)
		for (int j = -2; j <= 2; j++)
			points.push_back(dirAt(mul(PI, ratio(j, 4)) * 85 / 90, mul(PI, ratio(i, 3))));
	points.push_back(dirAt(PI / 2, 0));
	points.push_back(dirAt(-PI / 2, ratio(1, 3)));
	int rivers = 0, lakes = 0;
	for (int32_t k = 0; k < g.size(); k += 97) {
		if (g.river(k) && rivers < 12) {
			points.push_back(sphere.centre(k));
			rivers++;
		} else if (g.lake[k] && lakes < 6) {
			points.push_back(sphere.centre(k));
			lakes++;
		}
	}
	int volcanoes = 0;
	for (const Volcano &v : g.volcanoes) {
		if (!v.active || volcanoes == 2)
			continue;
		points.push_back(v.at);
		points.push_back(dirAt(latitudeOf(v.at) + w.angle(v.radius / 2), longitudeOf(v.at)));
		volcanoes++;
	}
	return std::vector<Place>(points.begin(), points.end()); // (2^30 a unit)
}

// Soil under each biome (assets/world/biomes.json): its top's depth (none if plain stone), its filler's (SOIL: the
// column's soil, as deep as terragen says) and its riverbed's (SOIL: the column's soil, all of it, no filler under it).
constexpr int SOIL = -1;
struct Laid
{
	int top, filler, bed;
};
Laid laid(Biome b)
{
	switch (b) {
	// (sprint 194: the sea's floor and the shore are the column's soil, laid as sand or gravel)
	case Biome::Deep: case Biome::SeaIce: case Biome::Ocean: return { 1, SOIL, SOIL };
	case Biome::Beach: return { 2, SOIL, SOIL };
	case Biome::Desert: return { 2, 6, SOIL };
	case Biome::Rock: return { 0, 0, SOIL };
	case Biome::Snow: return { 1, 0, SOIL };
	case Biome::Regolith: case Biome::Mare: case Biome::Dust: case Biome::Sulfur: return { 2, 0, 2 };
	case Biome::SaltFlat: return { 1, SOIL, SOIL };
	case Biome::Marsh: return { 2, SOIL, SOIL };
	default: return { 1, SOIL, SOIL }; // the living land: grass over the column's soil
	}
}

Predicted predict(const World &w, const Place &at)
{
	const Ground gr = w.ground(at, w.sunlight(at, std::nullopt));
	Predicted out{ .terrain = WATER_LEVEL + gr.terrain, .water = gr.kind == Water::None ? NONE : WATER_LEVEL + gr.water, .kind = gr.kind,
		.biome = gr.column.biome, .deep = "", .bed_top = "-" };
	// how deep the generator lays soil here, and (under water, on a bed of the column's soil) its bed's top
	const bool bed = (gr.kind == Water::River || gr.kind == Water::Lake) && gr.water > gr.terrain;
	const Laid l = laid(gr.column.biome);
	const Soil s = w.soil(at, gr, w.strata(at, gr));
	const int deep = std::max(1, s.depth), filler = l.filler == SOIL ? deep : l.filler;
	int soil = l.top + filler;
	if (bed && l.bed != SOIL) {
		soil = l.bed + filler;
	} else if (bed) {
		const Soil top = soilLayer(s, 0);
		const int stony = soilStony(top.stones);
		out.bed_top = std::string("core:soil_") + ROCK_NAMES[(int)soilRock(top.parent)] + (stony ? std::string("_") + SOIL_STONY_NAMES[stony] : "");
		soil = deep;
	}
	// its top, where the biome's is the column's soil: as weathered, or as wind and water laid it; grown over, dry
	const std::string biome = BIOME_NAMES[(int)gr.column.biome];
	const Soil top = soilLayer(s, 0);
	const int stony = LAID.count(biome) ? LAID.at(biome) : soilStony(top.stones);
	out.top = std::string("core:soil_") + ROCK_NAMES[(int)soilRock(top.parent)] + (stony ? std::string("_") + SOIL_STONY_NAMES[stony] : "") +
			(COVER.count(biome) && gr.kind == Water::None ? "_" + COVER.at(biome) : "");
	const int depth = 20, below = depth - soil;
	const Strata st = w.strata(at, gr);
	const Rock rock = w.rock(st, below, out.terrain - depth);
	const Cave cave = w.cave(st, rock, depth, out.terrain - depth, gr.kind != Water::None && gr.kind != Water::Lava);
	const Ore ore = w.ore(st, rock, below, out.terrain - depth);
	out.deep = cave == Cave::Air ? "air"
			: cave == Cave::Water ? "core:water_source"
			: cave == Cave::Lava ? "core:lava_source"
			: ore != Ore::None ? std::string("mapgen_ore_") + ORE_NAMES[(int)ore] // (by the generator's alias: which block it is is data)
					   : std::string("mapgen_rock_") + ROCK_NAMES[(int)rock];
	return out;
}

Found column(TestWorld &world, v3s16 p)
{
	const NodeDefManager *ndef = world.world().defs.ndef();
	const auto isWater = [](const std::string &n) {
		return n == "core:water_source" || n == "core:water_flowing" || n == "core:ice" || n == "core:lava_source" || n == "core:lava_flowing";
	};
	Found out{ .ground = std::nullopt, .top = "none", .deep = "none", .water = NONE };
	for (s16 y = 260; y >= -120; y--) {
		const std::string name = world.node(v3s16(p.X, y, p.Z));
		if (isWater(name)) {
			if (out.water == NONE)
				out.water = y;
		} else if (name != "air" && name != "ignore" && name != "core:seam" && itemgroup_get(ndef->get(name).groups, "plant") == 0 &&
				name != "core:cactus" && itemgroup_get(ndef->get(name).groups, "lying") == 0) {
			out.ground = y;
			out.top = name;
			out.deep = world.node(v3s16(p.X, (s16)(y - 20), p.Z));
			return out;
		}
	}
	return out;
}

} // namespace
