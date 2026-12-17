// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/terragen/src/land/detail.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/stages.h"
#include "library/universe/worlds/gen/terra/terragen/src/world.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/shape/drainage.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/surface/lid.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/climate/climate.h"
#include "library/universe/space/system/planet.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/grid/plates.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/noise.h"
#include "library/universe/space/system/sun.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/parallel.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/progress.h"
#include "library/universe/worlds/gen/terra/terragen/src/land/rivers/water_top.h"
#include <algorithm>
#include <cmath>
#include <future>
#include <mutex>
#include <stdexcept>

namespace terragen {







int32_t World::blocksBetween(const Place &a, const Place &b) const
{
	return (int32_t)(blocksFine(chord(a, b)) >> FRAC);
}

std::array<int32_t, 3> World::solid(const Place &d, int32_t y) const
{
	const int64_t r = m_radius + toFix(y); // blocks from the centre, fixed
	// rounded: (c · r) / 2^(30 + 16), half up
	auto at = [&](int32_t c) { return (int32_t)((mulShift(c, r, PLACE_FRAC + FRAC - 1) + 1) >> 1); };
	return { at(d.x), at(d.y), at(d.z) };
}

fix World::sunlight(const Place &d, std::optional<fix> date) const
{
	return terragen::sunlight(m_code, map::v(d.dir()), date);
}

fix World::hardness(const Dir &d) const
{
	const stages::Timer timer(stages::Stage::Hardness);
	const Grid &g = *m_grid;
	const Sphere::Spot spot = gridSphere().spot(d);
	fix h = 0;
	for (int k = 0; k < 3; k++)
		h += mul(HARD[(int)g.province[spot.cells[k]]], spot.weights[k]);
	// sand and silt laid along it bury the rock
	return mul(h, ONE - alluvium(between(g.sediment, d)));
}

int32_t World::cell(const Dir &d) const
{
	return gridSphere().cell(d);
}

// Volcanoes by their magma (sprint 112). Basalt is runny: its lava runs far
// and builds shields, broad and convex (1 − x²: Mauna Loa's); andesite is
// sticky and builds stratocones, steep and concave ((1 − x)²: Fuji's), and
// fissures between, (1 − x)^1.5. A caldera's floor is flat under walls
// CALDERA_WALL of its radius thick; a crater's is a bowl. Age cuts ravines
// down the flanks (RAVINES_BLOCKS apart round the mountain, up to
// RAVINE_DEPTH of the flank's height at the oldest, fading toward the
// summit; a young cone's only gullied): drainage running away from the
// summit every way.
// the finest lattice this thread's columns read (World::Coarse), place units
thread_local int64_t t_least = 0;
// whether this thread's coarse rivers are widened to show on every cell (World::Coarse)
thread_local bool t_widened = true;

fix World::between(const std::vector<fix> &f, const Dir &d) const
{
	const Sphere::Spot spot = gridSphere().spot(d);
	int64_t sum = 0;
	for (int k = 0; k < 3; k++)
		sum += (int64_t)f[spot.cells[k]] * spot.weights[k];
	return (fix)(sum >> FRAC);
}

Biome World::bareBiome(const Dir &d, bool flooded) const
{
	const Processes &p = m_code.processes;
	// what's left of the seas' water, frozen at the poles (Mars's caps reach
	// some 70°–80°), its edge wandering
	if (p.ancient_water > 0 && fabsx(latitudeOf(d)) + fbm(d, m_code.seed_hash + CAP, 12, 3, HALF) / 8 > ratio(1309, 1000)) // 75°
		return Biome::Snow;
	// fresh dark lava showing through the sulfur that snows on it
	if (p.eruptions > 0 && fbm(d, m_code.seed_hash + FLOW, 24, 4, HALF) > ratio(15, 100))
		return Biome::Rock;
	return (flooded ? FLOODED : BARE)[(int)p.bare];
}

bool World::bySea(const Dir &d) const
{
	const Grid &g = *m_grid;
	const Sphere &sphere = gridSphere();
	for (int32_t i : sphere.spot(d).cells) {
		if (g.base[i] < 0)
			return true;
		for (const int32_t *p = sphere.neighboursBegin(i); p != sphere.neighboursEnd(i); p++)
			if (g.base[*p] < 0)
				return true;
	}
	return false;
}

Column World::column(const Place &p, fix sun) const
{
	const stages::Timer timer(stages::Stage::Column);
	// the climate and the grid's fields: at cell scale
	const Dir d = p.dir();
	const WorldCode &c = m_code;
	const fix v = map::v(d);
	fix e = between(m_grid->base, d);
	if (e >= 0) // only the land wears down; the sea floor stays as made
		e = std::max<fix>(e + between(m_grid->worn, d), 0);
	// the year's heat here, the season's on top (by the sunlight above the
	// year's), cooler with height
	fix heat = between(m_grid->heat, d) + mul(sun - terragen::sunlight(c, v, std::nullopt), between(m_grid->heat_gain, d))
			- mul(maxx(0, e), LAPSE);
	// the climate's rain here, in each season; the hemisphere decides which is summer
	fix north = between(m_grid->rain_season[0], d), south = between(m_grid->rain_season[1], d);
	fix rain = (north + south) / 2;
	fix summer = v < HALF ? north : south, winter = v < HALF ? south : north;
	// (a dry body has no rain in either season, and no seasonality of it)
	fix season = summer + winter > 0 ? div(summer - winter, summer + winter) : 0;
	// as the grid reads it (grid.cpp): the seasons' fields are interpolated and
	// can dip to nothing in the driest places; below 1/100 it's as dry as dry
	// gets (−1) either way
	fix wet = clamp(log2(maxx(rain, ratio(1, 100))) / 2, -ONE, ONE);

	Biome biome = classify(e, heat, wet, season);
	// a beach only where sand gathers or the rock is soft; a hard coast is
	// cliffs (ground()), its top the land's biome
	if (biome == Biome::Beach && c.processes.water && hardness(d) > HALF)
		biome = classify(ratio(3, 100), heat, wet, season);
	// and only by the sea: low land inland (a worn shield, a plain) is the
	// land's own (low alone, a third of some worlds' land was sand)
	if (biome == Biome::Beach && c.processes.water && !bySea(d))
		biome = classify(ratio(3, 100), heat, wet, season);
	// and only where waves sort the sand from the mud: a sheltered shore a
	// river's silt reaches is mudflat, the land's own at its edge (sprint 112)
	if (biome == Biome::Beach && c.processes.water && between(m_grid->surf, d) < CALM && alluvium(between(m_grid->sediment, d)) >= HALF)
		biome = classify(ratio(3, 100), heat, wet, season);
	// a lifeless body: one bare biome over all of it, low ground and poles too
	if (!c.processes.life)
		biome = bareBiome(d, between(m_grid->mare, d) > 0);
	return { e, heat, wet, rain, season, biome };
}

fix World::temperature(const Place &d, fix date, fix hour) const
{
	Column c = column(d, sunlight(d, date));
	// warmest at 15:00, coldest at 03:00
	// (none where the sun never moves)
	fix daily = m_code.processes.facing_star ? 0 : mul(dailySwing(c), cos(mul(TWO_PI, hour - ratio(5, 8))));
	return celsiusOf(c.heat) + daily;
}


World::Coarse::Coarse(const World &world, int64_t cell_blocks, bool widened)
{
	t_widened = widened;
	t_least = cell_blocks > 1 ? (int64_t)(((__int128)cell_blocks * PLACE_ONE << FRAC) / world.m_radius) : 0;
}

World::Coarse::~Coarse()
{
	t_least = 0;
	t_widened = true;
}

namespace {

// what this thread's streams last read (World::streamsAt)
struct StreamsAt
{
	uint64_t owner = 0;
	int64_t least = 0;
	Place at{};
	Streams::Read read;
};
thread_local StreamsAt t_streams;

} // namespace

const Streams::Read &World::streamsAt(const Place &at, int64_t above) const
{
	const int64_t least = t_least > 0 ? blocksFine(t_least) : 0;
	t_streams.read = m_streams->read(at, above, least);
	t_streams.owner = m_streams->owner();
	t_streams.least = least;
	t_streams.at = at;
	return t_streams.read;
}

const Streams::Read *World::streamsRead(const Place &at) const
{
	const int64_t least = t_least > 0 ? blocksFine(t_least) : 0;
	const StreamsAt &s = t_streams;
	if (!m_streams || s.owner != m_streams->owner() || s.least != least || s.at.x != at.x || s.at.y != at.y || s.at.z != at.z)
		return nullptr;
	return &s.read;
}

} // namespace terragen
