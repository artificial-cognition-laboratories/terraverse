// Terraverse: the checks' probes of the world model, the far view and the bodies
// (sprint 119: were Lua mods in scripts/{terragen,far,bodies}-check). See probe.h.
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "tests/probe/probe.h"

#include "src/engine/runtime/state/environment/environment.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/server/server.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "library/universe/space/system/system.h"
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <sstream>

namespace probe {

namespace {

constexpr double DEG = M_PI / 180;

// how many of the weather's events are happening (a bit each)
int events(uint32_t bits)
{
	int n = 0;
	for (; bits; bits &= bits - 1)
		n++;
	return n;
}

std::string str(v3s16 p)
{
	return format("(%d,%d,%d)", p.X, p.Y, p.Z);
}

// What a block is to the far view: air, a tree, a plant, liquid or solid.
std::string kind(Context &c, const std::string &name)
{
	if (name == "air" || name == "core:seam" || name == "ignore") // (seam: above the tile's top)
		return "air";
	const ContentFeatures &f = c.def(name);
	if (itemgroup_get(f.groups, "tree") > 0 || itemgroup_get(f.groups, "leaves") > 0)
		return "tree";
	// planted after: tufts, cacti, flora's stems and flowers
	if (itemgroup_get(f.groups, "plant") > 0 || f.drawtype == NDT_PLANTLIKE || f.drawtype == NDT_NODEBOX)
		return "plant";
	// (the world's water is the matter's since sprint 80: group liquid, no the engine liquidtype)
	if (f.liquid_type != LIQUID_NONE || itemgroup_get(f.groups, "liquid") > 0 || name == "core:ice")
		return "liquid"; // a frozen sea's top is its water
	return "solid";
}

} // namespace

// apps/game/tests/checks/far.sh: the far view draws each column as terraSurface says the generator
// makes it. Areas generated for real and compared, column by column: the ground (its
// block and height) and any water over it. FAR_BODY: another body's land, not the home's.
void far(Context &c)
{
	const s16 SIZE = 96;
	const char *env = std::getenv("FAR_BODY");
	const std::optional<int> body = env && *env ? std::optional(c.body(env)) : std::nullopt;
	const int b = body.value_or(planet::Atlas::HOME);
	// by the middle of six regions, found by place: five segments' middles on the equator,
	// and the north pole; each a degree north-east of the middle, within one tile
	std::vector<v3s16> areas;
	for (double lon : { 7.5, 82.5, 157.5, 232.5, 307.5 })
		areas.push_back(*c.atlasNode(1 * DEG, (lon + 1) * DEG, 0, b));
	areas.push_back(*c.atlasNode(89.5 * DEG, 45 * DEG, 0, b));
	// and woods, for the trees: the four places of a coarse sweep where plants grow thickest
	{
		std::vector<std::pair<double, v3s16>> woods;
		// (30 places: each pages a tile in, and a paged world's window holds a couple of hundred)
		for (int lat = -40; lat <= 40; lat += 20)
			for (int lon = 5; lon < 360; lon += 60)
				if (const std::optional<v3s16> at = c.atlasNode(lat * DEG, lon * DEG, 0, b); at && c.place(*at))
					woods.push_back({ terraCover(c.server()->world(), *at), *at });
		std::sort(woods.begin(), woods.end(), [](const auto &x, const auto &y) { return x.first > y.first; });
		for (size_t k = 0; k < woods.size() && k < 4; k++) {
			c.say(format("FAR wood at %d %d: cover %.2f", woods[k].second.X, woods[k].second.Z, woods[k].first));
			areas.push_back(woods[k].second);
		}
	}
	struct Totals { long columns = 0, ground = 0, water = 0, rooted = 0, seam = 0, trunks = 0, far_trunks = 0, both = 0, wood = 0, plants = 0, crowns = 0, sprigs = 0; double expected = 0, stamped = 0, stamped_top = 0, averaged = 0, averaged_top = 0; int shown = 0; };
	auto totals = std::make_shared<Totals>();
	auto pending = std::make_shared<size_t>(areas.size());
	const auto miss = [&c, totals](const char *what, int x, int z, const std::string &want, const std::string &got) {
		if (totals->shown++ < 12)
			c.say(format("FAR miss %s at %d %d: far %s, world %s", what, x, z, want.c_str(), got.c_str()));
	};
	c.after(0, [&c, areas, body, totals, pending, miss, SIZE] {
		// facing its star: a new player starts where it's livable, under a sun that stays
		if (terraFacingStar(c.server()->world(), planet::Atlas::HOME)) {
			const v3s16 at = c.spawn();
			const TerraSun sun = *terraSun(c.server()->world(), intToFloat(at, 1));
			const TerraClimate climate = terraClimate(c.server()->world(), intToFloat(at, 1));
			c.say(format("FAR held turns %g elevation %.1f daylight %g temperature %.1f", sun.turns, sun.elevation,
					sun.daylight, climate.temperature));
			if (!(sun.turns == 0 && sun.elevation > -30 && sun.elevation < 45))
				throw BaseException("far probe: the sun where a new player starts");
			if (!(climate.temperature > -15 && climate.temperature < 45))
				throw BaseException("far probe: the climate where a new player starts");
		}
		for (const v3s16 &a : areas) {
			// (another body's land isn't near the home's sea level: round its own ground there)
			const s16 middle = body ? terraSurface(c.server()->world(), v3s16(a.X, 0, a.Z)).ground : 0;
			const v3s16 minp(a.X, body ? middle - 200 : -200, a.Z);
			const v3s16 maxp(a.X + SIZE - 1, body ? middle + 200 : 255, a.Z + SIZE - 1);
			c.emerge(minp, maxp, [&c, minp, maxp, totals, pending, miss] {
				// the edges' trees lean in from chunks outside the area: skip a margin
				for (s16 z = minp.Z + 12; z <= maxp.Z - 12; z++)
					for (s16 x = minp.X + 12; x <= maxp.X - 12; x++) {
						// a column that's no place on the planet (seam) has no land to compare
						if (!c.place(v3s16(x, 0, z))) {
							totals->seam++;
							continue;
						}
						const TerraSurface s = terraSurface(c.server()->world(), v3s16(x, 0, z));
						// the real column, top down
						std::optional<std::pair<int, std::string>> ground, water;
						for (s16 y = maxp.Y; y >= minp.Y; y--) {
							const std::string name = c.node(v3s16(x, y, z));
							const std::string k = kind(c, name);
							if (k == "tree" || k == "plant")
								(k == "tree" ? totals->wood : totals->plants)++;
							if (k == "liquid" && !water)
								water = std::pair{ (int)y, name };
							if (k == "solid") {
								ground = std::pair{ (int)y, name };
								break;
							}
						}
						// the trees: a trunk where the generator stood one, and where the far view's finest tile does
						// (its hand-over to the near world: the same trees, or the boundary shows a forest that isn't)
						// (its base: the first node over the ground that isn't water, a trunk over a shallow standing above it)
						s16 base = s.ground + 1;
						while (base < s.ground + 4 && kind(c, c.node(v3s16(x, base, z))) == "liquid")
							base++;
						// (a plant's own blocks, its wood or a cactus's flesh)
						const auto planted = [&](v3s16 p) { const std::string n = c.node(p); return kind(c, n) == "tree" || n.rfind("core:plant_", 0) == 0; };
						const bool trunk = planted(v3s16(x, s.ground, z)) || planted(v3s16(x, base, z));
						const bool far_trunk = terraFarTrunk(c.server()->world(), v3s16(x, 0, z));
						{
							// a crown's sprig at its foot: a tree the generator stood, wood in the map or not
							const v3s16 foot(x, s.ground + 1, z), bp = getNodeBlockPos(foot);
							if (MapBlock *block = c.env().getMap().getBlockNoCreateNoEx(bp))
								if (const sprig::Sprig *sp = block->m_sprigs.get(foot - bp * MAP_BLOCKSIZE))
									(sp->crown() ? totals->crowns : totals->sprigs)++;
						}
						totals->expected += terraFarTrees(c.server()->world(), v3s16(x, 0, z));
						{
							const TerraFarCanopy fc = terraFarCanopy(c.server()->world(), v3s16(x, 0, z));
							totals->stamped += fc.stamped;
							totals->stamped_top += fc.stamped_top;
							totals->averaged += fc.averaged;
							totals->averaged_top += fc.averaged_top * fc.averaged;
						}
						totals->trunks += trunk;
						totals->far_trunks += far_trunk;
						totals->both += trunk && far_trunk;
						if (trunk != far_trunk && totals->shown < 24) {
							std::string up;
							for (int y = s.ground - 1; y <= s.ground + 4; y++)
								up += " " + std::to_string(y) + "=" + c.node(v3s16(x, y, z));
							miss("trunk", x, z, far_trunk ? "a trunk" : "none", (trunk ? "a trunk" : "none") + std::string(" [") + up + " ]");
						}
						// a tree's trunk stands in its column's top block: that column can't be told
						if (kind(c, c.node(v3s16(x, s.ground, z))) == "tree") {
							totals->rooted++;
							continue;
						}
						totals->columns++;
						if (ground && ground->first == s.ground && ground->second == s.top) {
							totals->ground++;
						} else {
							std::string round;
							for (int y = s.ground + 2; y >= s.ground - 1; y--)
								round += (round.empty() ? "" : " ") + std::to_string(y) + "=" + c.node(v3s16(x, y, z));
							miss("ground", x, z, std::to_string(s.ground) + " " + s.top,
									(ground ? std::to_string(ground->first) + " " + ground->second : "none") + " [" + round + "]");
						}
						const std::string sw = s.water ? std::to_string(*s.water) + " " + s.liquid : "none";
						const std::string rw = water ? std::to_string(water->first) + " " + water->second : "none";
						// water that has flowed since it was generated is the world's doing
						const bool flowed = water && water->second.size() > 8 &&
								water->second.compare(water->second.size() - 8, 8, "_flowing") == 0;
						if (flowed || sw == rw)
							totals->water++;
						else
							miss("water", x, z, sw, rw);
					}
				if (--*pending > 0)
					return;
				c.say(format("FAR columns %ld ground %ld water %ld rooted %ld seam %ld", totals->columns, totals->ground,
						totals->water, totals->rooted, totals->seam));
				c.say(format("FAR trunks world %ld far %ld both %ld", totals->trunks, totals->far_trunks, totals->both));
				c.say(format("FAR blocks wood %ld plants %ld crowns %ld sprigs %ld", totals->wood, totals->plants, totals->crowns, totals->sprigs));
				c.say(format("FAR trees world %ld averaged %.0f", totals->crowns, totals->expected));
				c.say(format("FAR canopy stamped %.0f columns, top %.1f; averaged %.0f, top %.1f", totals->stamped,
						totals->stamped_top / std::max(1.0, totals->stamped), totals->averaged, totals->averaged_top / std::max(1.0, totals->averaged)));
				c.finish();
			});
		}
	});
}

// apps/game/tests/checks/terragen.sh: the surface node at each place listed in the world's
// points.txt (a direction per line, 2^30 a unit: terragen::Place); each column's water
// and solid surface, and what the world model says there (with the clock it read). Lines
// keyed by the place's number.
void terragen(Context &c)
{
	struct Point { double x, y, z; };
	std::vector<Point> points;
	{
		std::ifstream in(c.server()->getWorldPath() + DIR_DELIM "points.txt");
		if (!in)
			throw BaseException("terragen probe: no points.txt in the world");
		for (std::string line; std::getline(in, line);) {
			std::istringstream l(line);
			Point p;
			if (l >> p.x >> p.y >> p.z)
				points.push_back(p);
		}
	}
	const s64 TOP = c.atlas().body(planet::Atlas::HOME).params().height - 1; // above it is seam
	const auto isWater = [](const std::string &n) {
		return n == "core:water_source" || n == "core:water_flowing" || n == "core:ice" ||
				n == "core:lava_source" || n == "core:lava_flowing";
	};
	// the solid surface of a column (looking past small plants, cactus and what's lying
	// about, which stand on it), its name, and its water surface (−9999: none)
	const auto column = [&c, TOP, isWater](v3s16 p) {
		int water = -9999;
		for (s64 y = TOP; y >= -120; y--) {
			const std::string name = c.node(v3s16(p.X, y, p.Z));
			if (isWater(name)) {
				if (water == -9999)
					water = (int)y;
			} else if (name != "air" && name != "ignore" && c.group(name, "plant") == 0 && name != "core:cactus" &&
					c.group(name, "lying") == 0) {
				return std::tuple{ std::optional<int>((int)y), name, water };
			}
		}
		return std::tuple{ std::optional<int>(), std::string("none"), water };
	};
	// The surface node at a place; its column's own place is near it, not on it (a node
	// is a block across): that's logged as MAP
	const auto onMap = [&c](const Point &d) {
		const double lat = std::atan2(d.y, std::sqrt(d.x * d.x + d.z * d.z)), lon = std::atan2(d.z, d.x);
		const std::optional<v3s16> n = c.atlasNode(lat, lon, 0);
		if (!n)
			throw BaseException(format("terragen probe: no surface node at %.4f %.4f", lat, lon));
		return *n;
	};
	auto remaining = std::make_shared<size_t>(points.size());
	const auto probe = [&c, points, onMap, column, remaining] {
		for (size_t i = 0; i < points.size(); i++) {
			const int id = (int)i + 1;
			const v3s16 p = onMap(points[i]);
			const TerraPlace place = *terraPlace(c.server()->world(), intToFloat(p, 1));
			c.say(format("MAP %d %lld %lld %lld", id, (long long)place.x, (long long)place.y, (long long)place.z));
			c.emerge(v3s16(p.X, -160, p.Z), v3s16(p.X, 260, p.Z), [&c, id, p, column, remaining] {
				const auto [y, name, water] = column(p);
				// and the block 20 below the surface: rock, ore or cave
				const std::string deep = y ? c.node(v3s16(p.X, *y - 20, p.Z)) : "none";
				c.say(format("PROBE %d %s %s %d %s", id, y ? std::to_string(*y).c_str() : "nil", name.c_str(), water, deep.c_str()));
				const v3f pos(p.X, 0, p.Z);
				const TerraSun sun = *terraSun(c.server()->world(), pos);
				const TerraClimate climate = terraClimate(c.server()->world(), pos);
				const TerraCalendar calendar = terraCalendar(c.server()->world());
				std::string province = terraProvince(c.server()->world(), pos);
				for (char &ch : province)
					if (ch == ' ')
						ch = '_';
				ServerEnvironment &env = c.env();
				c.say(format("TERRA %d %d %.17g %u %u %.6f %.6f %.6f %.6f %.6f %s %s %.6f %s", id, (int)env.getDayCount(),
						(double)env.getTimeOfDayF(), calendar.year, calendar.day, calendar.date, sun.latitude,
						sun.declination, sun.elevation, sun.daylight, sun.season, climate.biome.c_str(),
						climate.temperature, province.c_str()));
				// at the ground, where the climate is
				const TerraWeather w = *terraWeather(c.server()->world(), v3f(p.X, std::max(y.value_or(0), 1), p.Z));
				c.say(format("WEATHER %d %.4f %.4f %.4f %.4f %.4f %d %d %.4f", id, w.sample.temperature - 273.15,
						climate.temperature, w.sample.precipitation, w.sample.pressure / 100, w.sample.cloud,
						events(w.sample.events), (int)env.getDayCount(), (double)env.getTimeOfDayF()));
				// and what that weather does to the top of the column (snow, ice), applied
				std::optional<v3s16> top;
				if (water != -9999)
					top = v3s16(p.X, water, p.Z);
				else if (y)
					top = v3s16(p.X, *y, p.Z);
				if (top) {
					const std::string before = c.node(*top);
					const TerraWeather here = *terraWeather(c.server()->world(), intToFloat(*top, 1));
					std::string action = terraWeatherAct(c.server()->world(), *top);
					if (action.empty())
						action = "none";
					const std::string now = c.node(action == "snow" ? *top + v3s16(0, 1, 0) : *top);
					c.say(format("ACT %d %s %s %s %.3f %s %.4f", id, before.c_str(), action.c_str(), now.c_str(),
							here.sample.temperature - 273.15, here.sample.snow ? "true" : "false", here.sample.precipitation));
				}
				if (--*remaining == 0)
					c.finish();
			});
		}
	};
	// once the world's weather is open (a new world's settles on a worker as it starts):
	// what's logged reads it
	auto ready = std::make_shared<std::function<void()>>();
	*ready = [&c, points, onMap, probe, ready] {
		const v3s16 first = onMap(points.at(0));
		if (terraWeather(c.server()->world(), v3f(first.X, 1, first.Z)))
			probe();
		else
			c.after(0.5, *ready);
	};
	c.after(1, [ready] { (*ready)(); });
}

} // namespace probe
