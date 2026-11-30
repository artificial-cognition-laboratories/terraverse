// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/world/terragen/src/world.h"
#include "library/world/terragen/src/grid/drainage.h"
#include "library/world/terragen/src/surface/lid.h"
#include "library/world/terragen/src/grid/climate.h"
#include "library/world/terragen/src/system/planet.h"
#include "library/world/terragen/src/grid/plates.h"
#include "library/world/terragen/src/base/noise.h"
#include "library/world/terragen/src/system/sun.h"
#include "library/world/terragen/src/base/parallel.h"
#include "library/world/terragen/src/base/progress.h"
#include "library/world/terragen/src/rivers/water_top.h"
#include <algorithm>
#include <cmath>
#include <future>
#include <mutex>
#include <stdexcept>

namespace terragen {

enum MareStream : uint32_t { WRINKLE = 239, RILLE = 241, DOME = 251, RAY = 257, LINEA = 263, CHAOS = 293, CAP = 307, FLOW = 311, CANYON = 313, PATERA = 317, FOLDS = 367 };

const char *const BIOME_NAMES[(int)Biome::Count] = {
	"deep", "ocean", "seaice", "beach", "desert", "savanna", "grassland",
	"forest", "jungle", "taiga", "tundra", "rock", "snow", "monsoon", "mediterranean", "regolith", "mare", "dust", "sulfur",
	"saltflat", "marsh", "floodplain",
};

// Real land's roughness: amplitude ∝ wavelength^0.8, so each octave (half
// the wavelength) 2^−0.8 of the last
static const fix DETAIL_SLOPE = ratio(8, 10);
static const fix DETAIL_PERSISTENCE = ratio(574, 1000);
// (an fbm's typical swing is a third of its range: this is its range)
static const int32_t DETAIL_M = 1500;

// Each octave of the detail is read through one more turn of this rotation
// (a radian about (1, 2, 3), at 2³⁰), so the octaves' lattices never line
// up: alone they share the axes, and their cells show as squares
static const int64_t TURN[3][3] = {
	{ 615402086, -653915903, 588723848 },
	{ 794943514, 721172795, -29935152 },
	{ -377182430, 453017987, 897457310 },
};

static Place turned(const Place &p)
{
	auto row = [&](int k) { return (int32_t)((TURN[k][0] * p.x + TURN[k][1] * p.y + TURN[k][2] * p.z) >> 30); };
	return Place(row(0), row(1), row(2));
}

// The detail's noise, −1..1: rolling (fbm) and ridged (each octave folded at
// its middle: sharp crests, V-shaped valleys), mixed `ridges` of the way
static fix detailNoise(Place d, uint32_t seed, int32_t frequency, int octaves, fix ridges)
{
	fix sum = 0, amp = ONE, norm = 0;
	for (int o = 0; o < octaves; o++) {
		const fix n = noise(d, seed + (uint32_t)o * 1013u, frequency);
		sum += mul(amp, ridges > 0 ? n + mul(ridges, ONE - 2 * std::abs(n) - n) : n);
		norm += amp;
		amp = mul(amp, DETAIL_PERSISTENCE);
		frequency *= 2;
		d = turned(d);
	}
	return div(sum, norm);
}

// Fold ridges: this many a cell, on worlds whose cells can hold them (blocks),
// and this high (metres), young and worn down. Thrust-faulted ridges are
// steep toward the belt's edge (Davis, Suppe & Dahlen 1983; papers only)
static const int32_t FOLD_WAVES = 4, FOLD_CELL_LEAST = 256;
static const int32_t FOLD_M = 650, FOLD_OLD_M = 250;
static const fix FOLD_STEEP = ratio(30, 100);

World::World(const WorldCode &code) :
	m_code(code), m_grid(gridFor(code)), m_radius(radiusOf(code)),
	m_cell_blocks(cellBlocksOf(code)),
	// rivers' width: by the planet's size against the default's (16 384 round), never narrower
	// meanders: about a wave a cell, counted round the equator as noise is
	m_meander((int32_t)std::max<int64_t>(8, ((int64_t)TWO_PI << FRAC) / gridSphere().spacing() >> FRAC)),
	m_height(heightScale(code)),
	m_metre(blocksPerMetre(code)),
	m_craters(code, m_radius, blocksPerMetre(code))
{
	// The detail between cells: real land's roughness falls as wavelength^0.8,
	// DETAIL_M at 4 km in a rising range; here from a cell's wavelength (in the
	// body's metres) down to 16 blocks, in blocks
	const fix s = blocksPerMetre(code);
	const int64_t cell_m = (m_cell_blocks << FRAC) / s; // fixed, 64 bits
	const fix top = pow((fix)std::max<int64_t>(1, cell_m / 4000), DETAIL_SLOPE);
	m_detail = mul(mul(mul(toFix(DETAIL_M), top), s), code.processes.stiff);
	m_detail_octaves = 1;
	for (int64_t w = m_cell_blocks >> FRAC; w > 32; w /= 2)
		m_detail_octaves++;
	if (m_cell_blocks >> FRAC >= FOLD_CELL_LEAST)
		m_fold_waves = FOLD_WAVES;
	// the land below the grid where water wears it: the erosion filter's (sprint 116)
	if (code.processes.water)
		m_amplifier.emplace(*m_grid, m_radius >> FRAC, m_cell_blocks, m_height, m_metre, code.seed_hash);
	if (code.processes.water)
		m_landforms.emplace(Landforms::Opts{ /* grid */ *m_grid, /* code */ m_code, /* radius */ m_radius >> FRAC, /* meander */ m_meander });
	if (code.processes.water) {
		const Grid &g = *m_grid;
		m_upstream.assign((size_t)g.size(), -1);
		for (int32_t c = 0; c < g.size(); c++) {
			const int32_t r = g.receiver[c];
			if (r >= 0 && drawn(c) && (m_upstream[r] < 0 || g.drained[c] > g.drained[m_upstream[r]]))
				m_upstream[r] = c;
		}
		Step step(code.text, "rivers' runs");
		shapeRuns();
		deltas();
	}
	// (after the runs: the streams' trunks are their lines; before the runs'
	// levels: those are the streams' valley floors)
	if (code.processes.water) {
		m_streams.emplace(Streams::Opts{ /* grid */ *m_grid, /* world */ *this, /* amplifier */ *m_amplifier,
			/* radius */ m_radius >> FRAC, /* cell_blocks */ m_cell_blocks, /* height */ m_height, /* metre */ m_metre, /* seed */ code.seed_hash });
		profileRuns();
	}
	// rays fade within a billion years or so (space weathering darkens them):
	// of the craters made after the lava, the wide ones a third of the time
	for (size_t k = 0; k < m_grid->craters.size(); k++) {
		const Crater &c = m_grid->craters[k];
		if (c.young && c.complex && plates::mix((uint32_t)k, RAY, m_code.seed_hash) % 3 == 0)
			m_rayed.push_back(c);
	}
}

std::shared_ptr<const World> worldFor(const WorldCode &code)
{
	using Built = std::shared_future<std::shared_ptr<const World>>;
	static std::mutex lock;
	static std::vector<std::pair<std::string, Built>> recent; // by the code's text, latest first
	std::promise<std::shared_ptr<const World>> building;
	Built built;
	bool mine = false; // this call builds it; else whoever is, waited for outside the lock
	{
		std::lock_guard<std::mutex> guard(lock);
		for (auto &entry : recent)
			if (entry.first == code.text)
				built = entry.second;
		if (!built.valid()) {
			mine = true;
			built = building.get_future().share();
			recent.insert(recent.begin(), { code.text, built });
			if (recent.size() > 4)
				recent.pop_back();
		}
	}
	if (mine) {
		beginMaking(code.text);
		try {
			building.set_value(std::make_shared<const World>(code));
			endMaking(code.text);
		} catch (...) {
			endMaking(code.text);
			building.set_exception(std::current_exception());
			std::lock_guard<std::mutex> guard(lock);
			// asked again, tried again
			recent.erase(std::remove_if(recent.begin(), recent.end(), [&](const auto &entry) { return entry.first == code.text; }), recent.end());
		}
	}
	return built.get(); // (rethrows what building it threw)
}

fix blocksPerMetre(const WorldCode &code)
{
	// √ of R / R⊕, with 16 bits more than a fix holds (the smallest world's
	// ratio is 27 / 65 536 as a fix)
	const int64_t ratio = std::min<int64_t>((int64_t)ONE << FRAC, (World::radiusOf(code) << FRAC) / EARTH_RADIUS_M);
	return sqrtWide64(ratio) >> 8;
}

// Rivers' width (sprint 110, by water since 116): as real rivers', RIVER_WIDTH
// × √ of the area they drain (m²) at Earth's rain: a metre for a square
// kilometre, 40 m for a thousand, two kilometres for the Amazon's (hydraulic
// geometry: width as √ of discharge). `water` is what runs off (Grid::
// discharge) over its area, in blocks², so a dry basin's river is thin. A
// planet R / R⊕ of Earth's is that much smaller across, so in blocks a river
// is river::WIDTH √water whatever its size, made river::BOLD times wider to be
// seen and sailed (never more than the land's own heights are made taller,
// √(R⊕ / R): a planet Earth's size has rivers as they are). Before, as wide
// as the heights: 8× on the default planet, and a river draining a few
// hundred km² was 170 m across.
int64_t World::riverWidth(int64_t water) const
{
	const int64_t blocks = mulShift((int64_t)isqrt((uint64_t)std::max<int64_t>(0, water)) * river::WIDTH, river::bold(m_metre), FRAC);
	return std::max<int64_t>(toFix(1), blocks);
}

int64_t World::radiusOf(const WorldCode &code)
{
	return ((int64_t)code.size << (2 * FRAC)) / TWO_PI;
}

int64_t World::cellBlocksOf(const WorldCode &code)
{
	return blocksOf(gridSphere().spacing(), radiusOf(code));
}

Place World::place(fix u, fix v)
{
	return dirAt(mul(HALF - v, PI), mul(u - HALF, TWO_PI));
}

fix World::u(const Dir &d)
{
	fix u = div(longitudeOf(d), TWO_PI) + HALF;
	return u >= ONE ? u - ONE : u < 0 ? u + ONE : u;
}

fix World::v(const Dir &d)
{
	return HALF - div(latitudeOf(d), PI);
}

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
	return terragen::sunlight(m_code, v(d.dir()), date);
}

/*
	Land biomes by climate, as data: the first niche a column fits. Heat
	(−1..1), wetness (−1..1, from the year's rain) and seasonality (1: the
	rain all falls in summer, −1: all in winter). Monsoon forest needs hot
	land whose rain comes in summer; Mediterranean scrub, mild land whose
	rain comes in winter. Hot land with a dry season and less rain is savanna.
*/
struct Niche
{
	fix heat_lo, heat_hi, wet_lo, wet_hi, season_lo, season_hi;
	Biome biome;
};

const fix ANY = toFix(9);

const Niche NICHES[] = {
	{ -ANY, -ratio(30, 100), 0, ANY, -ANY, ANY, Biome::Taiga },
	{ -ANY, -ratio(30, 100), -ANY, ANY, -ANY, ANY, Biome::Tundra },
	{ ratio(20, 100), ANY, ratio(5, 100), ANY, ratio(55, 100), ANY, Biome::Monsoon },
	{ ratio(35, 100), ANY, ratio(10, 100), ANY, -ANY, ratio(55, 100), Biome::Jungle },
	{ ratio(30, 100), ANY, -ratio(55, 100), ANY, ratio(25, 100), ANY, Biome::Savanna }, // a wet season, then a dry one
	{ ratio(19, 100), ANY, -ANY, -ratio(15, 100), -ANY, ANY, Biome::Desert }, // hot desert from an 18 °C year (Köppen's BWh)
	{ ratio(35, 100), ANY, -ANY, ANY, -ANY, ANY, Biome::Savanna },
	{ 0, ratio(35, 100), -ratio(60, 100), ratio(40, 100), -ANY, -ratio(30, 100), Biome::Mediterranean },
	{ -ANY, ANY, ratio(5, 100), ANY, -ANY, ANY, Biome::Forest },
	{ -ANY, ANY, -ANY, ANY, -ANY, ANY, Biome::Grassland },
};

// A lifeless body's one biome, by its bare ground (Surface; Soil never bare)
static const Biome BARE[] = { Biome::Rock, Biome::Rock, Biome::Desert, Biome::Snow, Biome::Regolith, Biome::Dust, Biome::Sulfur };
// …and on the maria's lava (dark regolith where it's ground to dust)
static const Biome FLOODED[] = { Biome::Rock, Biome::Rock, Biome::Desert, Biome::Snow, Biome::Mare, Biome::Dust, Biome::Sulfur };

static Biome classify(fix e, fix heat, fix wet, fix season)
{
	if (e < 0)
		return heat < -ratio(75, 100) ? Biome::SeaIce : e < -ratio(18, 100) ? Biome::Deep : Biome::Ocean;
	if (e < ratio(3, 100))
		return heat < -ratio(60, 100) ? Biome::Snow : Biome::Beach;
	if (heat < -ratio(60, 100))
		return Biome::Snow;
	if (e > ratio(50, 100))
		return heat < -ratio(10, 100) ? Biome::Snow : Biome::Rock;
	for (const Niche &n : NICHES)
		if (heat >= n.heat_lo && heat < n.heat_hi && wet >= n.wet_lo && wet < n.wet_hi && season >= n.season_lo && season < n.season_hi)
			return n.biome;
	return Biome::Grassland; // the last niche takes everything
}

// Coasts by their rock (sprint 97): how hard each province's rock is to the
// sea. Old shields and ranges' cores stand as cliffs; sediment basins, rifts
// and young volcanic ground give way to beaches and coves.
static const fix HARD[(int)Province::Count] = {
	ONE,               // shield
	ratio(85, 100),    // orogen
	ratio(60, 100),    // arc
	ratio(30, 100),    // rift
	0,                 // basin
	ratio(45, 100),    // volcanic
	0,                 // ocean floor
	ratio(70, 100),    // highland
	ratio(50, 100),    // mare
};

// waves under which a muddy shore stays mud (Grid::surf)
static const fix CALM = ratio(12, 100);

fix World::hardness(const Dir &d) const
{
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
static thread_local int64_t t_least = 0;
// whether this thread's coarse rivers are widened to show on every cell (World::Coarse)
static thread_local bool t_widened = true;

static const int32_t RAVINES_BLOCKS = 160;
// Lava plains: a young shield's or rift's flows, in PLAINS_LOBES lobes round
// it, as thick as a quarter of its height (PLAINS_THIN..PLAINS_THICK blocks;
// half that once it's no longer erupting)
static const int32_t PLAINS_LOBES = 10, PLAINS_THIN = 3, PLAINS_THICK = 16;
// Crater lakes: wetter than POOL_WET, in craters at least POOL_LEAST deep,
// filled to POOL_UNDER of their depth under the rim
static const fix POOL_WET = -ratio(20, 100), POOL_UNDER = ratio(30, 100);
static const int32_t POOL_LEAST = 4;
static const fix RAVINE_DEPTH = ratio(50, 100), RAVINE_WIDE = ratio(10, 100), CALDERA_WALL = ratio(15, 100);

static fix coneProfile(VolcanoKind kind, fix t)
{
	switch (kind) {
	case VolcanoKind::Arc: return mul(t, t);
	case VolcanoKind::Hotspot: case VolcanoKind::Giant: { const fix x = ONE - t; return ONE - mul(x, x); }
	default: return mul(t, sqrt(t));
	}
}

World::Volcanic World::volcanic(const Place &at, fix wet) const
{
	const Grid &g = *m_grid;
	Volcanic out;
	const int64_t tile = t_least > 0 ? blocksFine(t_least) : 0;
	int32_t i = cell(at);
	for (uint32_t k = g.volcano_start[i]; k < g.volcano_start[i + 1]; k++) {
		const Volcano &vo = g.volcanoes[g.volcano_list[k]];
		int64_t far = blocksFine(chord(at, Place(vo.at))); // blocks, fixed
		// (a patera's rim is a broken outline, never a circle)
		if (vo.kind == VolcanoKind::Patera && far < 2 * (int64_t)toFix(vo.radius))
			far = mulShift(far, ONE + fbm(at, m_code.seed_hash + PATERA + g.volcano_list[k], m_meander / 2, 3, HALF) / 4, FRAC);
		if (far >= toFix(vo.radius)) {
			if (floods(vo) && far < lavaReach(vo) * ONE) {
				// its plains: lobes of lava run out along the way from the
				// vent (a noise read by that way, and a finer one here),
				// thinning to their ends
				const Place v(vo.at);
				const Dir way = normalise((int64_t)at.x - v.x, (int64_t)at.y - v.y, (int64_t)at.z - v.z);
				const fix lobe = fbm(way, m_code.seed_hash + LAVA_PLAINS + g.volcano_list[k], PLAINS_LOBES, 2, HALF) * 2
						+ fbm(at, m_code.seed_hash + LAVA_PLAINS, m_meander * 4, 2, HALF) / 2;
				const fix reach = (fix)(((far >> FRAC) - vo.radius) * ONE / std::max<int64_t>(1, lavaReach(vo) - vo.radius));
				const fix thick = mul(smooth(clamp(lobe * 4, 0, ONE)), ONE - smooth(reach));
				const int32_t plain = floorInt(mul(thick, toFix(std::max(PLAINS_THIN, std::min(PLAINS_THICK, vo.height / 4)))) * (vo.age == 0 ? 2 : 1) / 2);
				if (plain > out.plain) {
					out.plain = plain;
					out.fresh = vo.age == 0;
				}
			}
			continue;
		}
		const fix d = (fix)far; // within its slopes: fits
		fix t = ONE - d / vo.radius;
		int32_t cone = floorInt(mul(toFix(vo.height), coneProfile(vo.kind, t)));
		if (d < toFix(vo.crater)) {
			fix r = div(d, toFix(vo.crater));
			fix rim_t = ONE - div(toFix(vo.crater), toFix(vo.radius));
			int32_t rim = floorInt(mul(toFix(vo.height), coneProfile(vo.kind, rim_t)));
			// a caldera: flat, then its wall; a crater: a bowl
			const fix fall = vo.caldera ? ONE - smooth(clamp(div(r - (ONE - CALDERA_WALL), CALDERA_WALL), 0, ONE)) : ONE - mul(r, r);
			// built from the vent's ground, so the rim is level and a lava lake sits flat in it
			out.floor = std::max(out.floor, vo.base + rim - floorInt(mul(toFix(vo.depth), fall)));
			if (vo.active)
				out.lava = std::max(out.lava, vo.base + rim - vo.depth / 2);
			// a quiet crater where it rains fills to under its rim (Crater
			// Lake, the maars'): to POOL_UNDER of its depth down
			else if (wet > POOL_WET && vo.depth >= POOL_LEAST)
				out.pool = std::max(out.pool, vo.base + rim - floorInt(mul(toFix(vo.depth), POOL_UNDER)));
			continue;
		}
		// the ravines: a noise read by which way the place lies from the vent
		// alone, so it's the same all down a line from the summit
		const int32_t round = std::max(6, (int32_t)((int64_t)vo.radius * 3 / RAVINES_BLOCKS));
		if (vo.kind != VolcanoKind::Giant && vo.kind != VolcanoKind::Patera && tile * round < toFix(vo.radius)) {
			const Place v(vo.at);
			const Dir way = normalise((int64_t)at.x - v.x, (int64_t)at.y - v.y, (int64_t)at.z - v.z);
			const fix n = std::abs(fbm(way, m_code.seed_hash + RAVINES + g.volcano_list[k], round, 2, HALF));
			const fix in = std::max<fix>(0, ONE - div(n, RAVINE_WIDE));
			const fix worn = ratio(1, 4) + vo.age * ratio(1, 4);
			const fix below_top = std::min<fix>(ONE, (ONE - t) * 4); // none at the summit
			cone -= floorInt(mul(toFix(cone), mul(mul(RAVINE_DEPTH, worn), mul(below_top, smooth(in)))));
		}
		out.raise = std::max(out.raise, cone);
	}
	return out;
}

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
	// the climate and the grid's fields: at cell scale
	const Dir d = p.dir();
	const WorldCode &c = m_code;
	const fix v = this->v(d);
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


// The daily swing either side of the day's mean, in °C: 6 where the air is
// average, 3 where soaked, 9 where arid; half that over water.
static fix dailySwing(const Column &c)
{
	fix swing = toFix(6) - c.wet * 3;
	return c.elevation < 0 ? swing / 2 : swing;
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

World::Folds World::folds(const Place &at) const
{
	Folds out;
	if (m_fold_waves == 0)
		return out;
	const Tectonics &t = m_grid->tectonics;
	const fix weight = between(t.fold, at);
	if (weight <= 0)
		return out;
	const uint32_t seed = m_code.seed_hash + FOLDS;
	// contours of the way in from the belt's edge, wandering by a ridge or so,
	// finer too, so they bend, split and close (the Appalachians' zigzags, the
	// Zagros' whalebacks), not run parallel for a continent;
	// (the cell's fraction is what's kept: a cell's height fits a fix)
	const fix front = between(t.front, at) + fbm(at, seed, m_meander, 2, HALF) / 4 + fbm(at, seed + 2, m_meander * 4, 2, HALF) / 12;
	const fix u = (fix)((front * m_fold_waves) & (ONE - 1));
	const fix up = u < FOLD_STEEP ? div(u, FOLD_STEEP) : div(ONE - u, ONE - FOLD_STEEP);
	out.crest = smooth(up);
	// each ridge plunges and dies out along its length, and the next takes over
	// (in patches: about half of a belt has standing ridges, the rest is worn low)
	const fix live = smooth(clamp(ratio(15, 100) + fbm(at, seed + 1, m_meander, 3, HALF) * 3, 0, ONE));
	const fix metres = toFix(FOLD_M) + mul(toFix(FOLD_OLD_M - FOLD_M), between(t.oldness, at));
	// (no steeper than the ridges are wide can carry)
	const fix most = (fix)std::min<int64_t>((m_cell_blocks / m_fold_waves) / 3, toFix(4000));
	out.height = mul(mul(std::min(mul(metres, m_metre), most), weight), live);
	return out;
}

// Glaciers ran where the yearly mean is now under GLACIAL_BELOW (°C)
static const fix GLACIAL_BELOW = toFix(1);
// Karst (sprint 112): limestone dissolves, so where thick beds of it lie
// in a wet climate the water goes underground. A humid basin's beds are
// limestone where a platform sea laid them (patches KARST_WAVES round the
// world, about a third of humid basins); there small streams sink into it
// and leave their valleys dry (rivers fed from beyond keep running), and
// sinkholes (dolines) pit the ground, DOLINE_WAVE blocks apart, up to
// DOLINE_DEEP deep.
static const int32_t KARST_WAVES = 20, DOLINE_WAVE = 48, DOLINE_DEEP = 6;
static const fix KARST_WET = ratio(15, 100), KARST_STREAM = toFix(6); // a stream this wide or more keeps running
static const fix DOLINE_FROM = ratio(45, 100);

fix World::karst(const Place &at, fix wet) const
{
	if (!m_code.processes.water || m_code.processes.eruptions > 0 || m_grid->province[cell(at)] != Province::Basin)
		return 0;
	const fix humid = smooth(clamp(div(wet - KARST_WET, ratio(30, 100)), 0, ONE));
	if (humid <= 0)
		return 0;
	const fix platform = smooth(clamp(fbm(at, m_code.seed_hash + KARST, KARST_WAVES, 2, HALF) * 4 - HALF, 0, ONE));
	return mul(humid, platform);
}

int32_t World::dolines(const Place &at, fix karst) const
{
	const int64_t tile = t_least > 0 ? blocksFine(t_least) : 0;
	if (karst <= 0 || tile * 2 >= toFix(DOLINE_WAVE))
		return 0;
	const int32_t waves = (int32_t)std::min<int64_t>(INT32_MAX / 4, (m_radius >> FRAC) * 6283 / 1000 / DOLINE_WAVE);
	const fix n = noise(at, m_code.seed_hash + KARST + 1, waves);
	if (n <= DOLINE_FROM)
		return 0;
	return floorInt(mul(toFix(DOLINE_DEEP), mul(karst, smooth(div(n - DOLINE_FROM, ONE - DOLINE_FROM)))));
}

// How much smoother a shield's bumps are than a young plain's (Tectonics::stable)
static const fix SHIELD_SMOOTH = ratio(60, 100);

// how far over and under the sea a coast is worn (blocks), and by how much at most;
static const int32_t COAST_REACH = 40, COAST_RELIEF = 20;
// how far a coast's height is read off, in cells, on the hardest rock
static const fix COAST_WARP = ratio(70, 100);

fix World::surface(fix e, const Place &d) const
{
	// The coast follows the land between cell centres, which alone would
	// draw it in the cells' straight edges: it wanders by noise about a cell
	// long (a few blocks of height, so flat coasts wander far, cliffs not).
	fix shore = fbm(d, m_code.seed_hash + SHORE, m_meander, 5, HALF);
	// (the amplifier's land stands on the grid's surface smooth between
	// cells: read straight between them, its facets showed)
	fix base = mul(m_amplifier ? m_amplifier->smooth(m_grid->eroded, d) : e, m_height) + shore * 3;
	// Bays and headlands. A rocky coast is ragged (coves, points, drowned
	// valleys: Cornwall, Brittany, Maine), a sandy one smooth and straight
	// (the sand fills its bays): near the sea, the land's height is read a
	// way off, by noise from a cell down to a sixteenth of one, as far as the
	// rock is hard. Then the soft beds between harder ones are worn back a
	// little further (beds: harder and softer rock come and go along a coast).
	// (over the sea, only its shallows: the deep floor is no coast)
	const fix inshore = base < 0 ? div(-base, toFix(COAST_REACH)) : div(base, toFix(COAST_REACH * 3));
	if (m_code.processes.water && inshore < ONE) {
		const Sphere &sphere = gridSphere();
		const Sphere::Spot spot = sphere.spot(d.dir());
		// how much of the cells' neighbourhood is sea, between the cells: a low
		// plain far inland isn't a coast
		fix coast = 0;
		for (int k = 0; k < 3; k++) {
			const int32_t c = spot.cells[k];
			int sea = m_grid->base[c] < 0, all = 1;
			for (const int32_t *p = sphere.neighboursBegin(c); p != sphere.neighboursEnd(c); p++, all++)
				sea += m_grid->base[*p] < 0;
			coast += mul(spot.weights[k], (fix)std::min<int64_t>(ONE, (int64_t)sea * 2 * ONE / all));
		}
		const fix hard = hardness(d.dir());
		const fix weight = mul(coast, ONE - smooth(inshore));
		if (weight > 0) {
			const fix reach = mul(mul(COAST_WARP, sphere.spacing()), ratio(25, 100) + mul(hard, ratio(75, 100)));
			const Dir at = d.dir();
			Dir w{};
			fix *const parts[3] = { &w.x, &w.y, &w.z };
			const fix along[3] = { at.x, at.y, at.z };
			for (int k = 0; k < 3; k++)
				*parts[k] = along[k] + mul(reach, clamp(fbm(d, m_code.seed_hash + SHORE + 3 + (uint32_t)k, m_meander, 4, ratio(55, 100)) * 3, -ONE, ONE)); // (an fbm swings a third of its range)
			fix ew = between(m_grid->base, w);
			if (ew >= 0)
				ew = std::max<fix>(ew + between(m_grid->worn, w), 0);
			base = lerp(base, mul(ew, m_height) + shore * 3, weight);
		}
		const fix beds = hard + fbm(d, m_code.seed_hash + SHORE + 2, m_meander * 2, 3, HALF) - HALF;
		const fix near = mul(ONE - smooth(clamp(div(std::abs(base), toFix(COAST_REACH)), 0, ONE)), coast);
		base += mul(mul(clamp(beds * 2, -ONE, ONE), toFix(COAST_RELIEF)), near);
	}
	const fix belt = between(m_grid->tectonics.belt, d);
	const fix range = clamp(div(belt - ratio(18, 100), ratio(62, 100)), 0, ONE);
	// Where water wears the land: its valleys cut from its streams, from the
	// grid's smooth surface, the erosion filter's ruggedness up their sides
	// (never to the sea)
	if (m_streams && base > 0) {
		const Streams::Read &read = streamsAt(d, base);
		// (the filter's ruggedness up the hillsides, none on a valley's floor:
		// a stream's bed is the streams' own)
		const fix up = smooth((read.hillside + ONE) / 2);
		// (and none under a stream's water: its bed is its own, which the
		// filter dug under on ground steep enough, sprint 120)
		const int64_t fine = up > 0 && read.level < 0 ? mulShift(m_amplifier->relief(d), up, FRAC) : 0;
		// and the landforms its setting, rock and climate make (the catalogue's), off the streams
		const int64_t form = read.level < 0 ? m_landforms->height({ d, e, hardness(d.dir()), t_least > 0 ? blocksFine(t_least) : 0 }) : 0;
		const int64_t land = read.land + std::clamp<int64_t>(fine, -base / 2, INT32_MAX / 2) + form;
		return std::max(toFix(1), (fix)std::clamp<int64_t>(land, INT32_MIN / 2, INT32_MAX / 2));
	}
	// The sea floor and a dry body's land: noise, fading to nothing at the
	// waterline (never more than half the height over or under it), so it
	// never flips land and sea column by column
	// (rougher where ranges are rising and with the Roughness setting;
	// gentler under the sea)
	fix detail;
	if (base < 0) {
		// the sea floor's, read through a warp half its coarsest lattice deep:
		// value noise alone shows its lattice as squares
		const int64_t by = PLACE_ONE / std::max(1, m_meander) / 2;
		const Place w = placeOf((int64_t)d.x + mulShift(fbm(d, m_code.seed_hash + DETAIL + 1, m_meander * 2, 2, HALF), by, FRAC),
				(int64_t)d.y + mulShift(fbm(d, m_code.seed_hash + DETAIL + 2, m_meander * 2, 2, HALF), by, FRAC),
				(int64_t)d.z + mulShift(fbm(d, m_code.seed_hash + DETAIL + 3, m_meander * 2, 2, HALF), by, FRAC));
		detail = detailNoise(w, m_code.seed_hash + DETAIL, m_meander, m_detail_octaves, range);
	} else {
		detail = detailNoise(d, m_code.seed_hash + DETAIL, m_meander, m_detail_octaves, range);
	}
	fix rugged = mul(ratio(1, 10) + mul(range, ratio(9, 10)), HALF + m_code.roughness);
	// a shield's worn smooth: gently rolling, not a plain's hummocks
	rugged = mul(rugged, ONE - mul(between(m_grid->tectonics.stable, d), SHIELD_SMOOTH));
	// (a dry body has no waterline: all of it as gentle as the low ground)
	if (base < 0 || !m_code.processes.water)
		rugged = rugged * 2 / 5;
	// lava set level: the maria are smooth plains (deeper than 125 m, a tenth)
	const fix lava = clamp(div(between(m_grid->mare, d), ratio(1, 40)), 0, ONE);
	rugged = mul(rugged, ONE - mul(lava, ratio(9, 10)));
	// a high plain's a plain
	rugged = mul(rugged, ONE - mul(between(m_grid->tectonics.plateau, d), ratio(85, 100)));
	fix amplitude = mul(m_detail, rugged);
	if (m_code.processes.water)
		amplitude = std::min<fix>(amplitude, std::abs(base) / 2);
	return base + mul(detail, amplitude);
}


// Rivers: segments from each river cell's centre to the centre of the cell it
// drains into. These say how wide, and how high the banks stand over the water.
static const int32_t BANK = 6;   // blocks beside the channel kept above the water
// Landforms: a floodplain beside a river this many times a river's least
// flow, up to this many blocks over its water and widths out; a marsh up to
// MARSH_TOP blocks over the sea, wetter than MARSH_WET, warmer than
// MARSH_COLD (frozen, it's tundra's bog), where at least MARSH_SILT of the
// ground is laid silt
static const int64_t FLOODPLAIN_FLOW = toFix(2);
static const int32_t FLOODPLAIN_RISE = 4, FLOODPLAIN_WIDTHS = 8, MARSH_TOP = 5;
static const fix MARSH_WET = 0, MARSH_COLD = ratio(-20, 100), MARSH_SILT = ratio(15, 100);
static const uint32_t MARSH_POOLS = 401;
// how far over a pan's level its floor may stand at its edge (blocks)
static const int32_t PAN_EDGE = 12;
// What grows, so can be a landform's: not sand, rock, ice or bare ground
static bool grows(Biome b)
{
	switch (b) {
	case Biome::Savanna: case Biome::Grassland: case Biome::Forest: case Biome::Jungle: case Biome::Taiga:
	case Biome::Monsoon: case Biome::Mediterranean: case Biome::Desert: return true;
	default: return false;
	}
}

// a run's fall per block of it under which a river meanders freely, and over which it barely does
static const fix MEANDER_FLAT = ratio(1, 1000), MEANDER_STEEP = ratio(12, 1000);
// and how much of that its banks let it, on the softest rock and the hardest
static const fix MEANDER_SOFT = ratio(120, 100), MEANDER_HARD = ratio(35, 100);
// a river system's own character: its meanders' turns RIVER_CHARACTER_LEAST
// to that and RIVER_CHARACTER_SPREAD of its kind's
static const fix RIVER_CHARACTER_LEAST = ratio(50, 100), RIVER_CHARACTER_SPREAD = ratio(70, 100);
// and each reach's along it, REACH_LEAST to REACH_MOST of that
static const fix REACH_LEAST = ratio(50, 100), REACH_MOST = ratio(140, 100);
// How the hills hold a river (RunShape::confined): its valley's depth
// (VALLEY_DEPTH · k_s · cell: Streams' at the cell's scale, RELIEF · 2^FALL)
// over its width, free under CONFINED_FROM, held over CONFINED_TO
static const fix VALLEY_DEPTH = ratio(64, 100);
// Steps unwarped() takes to find the column ground() warps onto a place
static const int UNWARP_STEPS = 4;
static const fix CONFINED_FROM = ratio(75, 100), CONFINED_TO = toFix(4);
// Held, it bends round its valley's spurs: one every SPUR of a cell along it,
// turning SPUR_TURN at most (radians, 29°)
static const fix SPUR = ratio(18, 100), SPUR_TURN = ratio(50, 100);
// Under SMALL blocks wide, a river wanders more than it loops
static const int32_t SMALL = 8;
// A free loop's length along the river: RiverLine::LOOP widths
static int64_t riverLoop(int64_t width) { return RiverLine::LOOP * std::max<int64_t>(width, toFix(4)); }
// A braided river (sprint 112): its width river_kind.h's; its bars, gravel islands at its water's level, stand where noise of about
// BRAID_BAR of its widths' wavelength along it (BRAID_LONG times shorter
// across) is over BRAID_DRY (of its swing, ±1), none within a block of its edges
static const fix BRAID_BAR = ratio(12, 10), BRAID_DRY = ratio(10, 100);
static const int32_t BRAID_LONG = 4;
// and never wider than a cell over this: wider, a run between two centres is
// a slab with straight banks, its ends not meeting the next run's
static const int64_t WIDEST = 6;

fix World::craters(const Place &at, Age age) const
{
	const Grid &g = *m_grid;
	const int32_t i = cell(at);
	fix sum = m_craters.height(at, g.crater_from, age, t_least);
	for (uint32_t k = g.crater_start[i]; k < g.crater_start[i + 1]; k++) {
		const Crater &c = g.craters[g.crater_list[k]];
		if (c.young == (age == Age::Young))
			sum += Craters::shape(c, at);
	}
	return sum;
}

// The lava's own relief (sprint 96; Watters & Johnson 2010, Head & Gifford
// 1980; papers only), each a share of the mares' noise: wrinkle ridges where
// the lava, cooling and sinking, buckled (sinuous, a few hundred metres
// high, a cell or so long); rilles, channels its flows cut (narrow, winding,
// a few tens of metres deep); domes, low shields over late vents.
static const int32_t CLIFF_M = 80, CLIFF_MIN = 6; // a sea cliff's height: metres, and blocks at the least
// blocks over the sea a beach reaches: its strand, and the berm storm waves
// throw up on top of it where the coast faces the open sea (Grid::surf)
static const int32_t BEACH_TOP = 3, BERM = 4;
static const int32_t WRINKLE_M = 300, RILLE_M = 250, DOME_M = 200, RIDGE_M = 200, CHAOS_M = 150;

// Dunes (sprint 112): sand the wind piles into ridges across it, where
// there's sand and nothing holds it. Ergs where it's dry and the rivers and
// basins left sand (an alluvial cover); foredunes behind a beach the open
// sea's waves feed, wet or dry. Each ridge rises gently into the wind
// (DUNE_STOSS of its wave) and falls steeply away from it, at most sand's
// angle of repose; their crests wander (DUNE_SWAY) and their height is the
// sand's. Dunes are sand's own physics, so blocks, not metres: the same on
// every planet. Each of the three cells round a place lays its ridges
// across its own wind and they're blended, so the wind can turn.
static const int32_t DUNE_WAVE = 96, DUNE_HIGH = 10; // blocks
static const fix DUNE_STOSS = ratio(80, 100), DUNE_SWAY = ratio(30, 100);
static const fix DUNE_DRY = ratio(30, 100), DUNE_DRIEST = ratio(70, 100); // −wet: dunes start, and are all the sand makes
static const fix DUNE_SURF = ratio(35, 100); // the waves past which a beach grows foredunes
static const int32_t FOREDUNE_BACK = 8; // blocks over the strand they reach
static const int32_t DUNE_PATCH = 2;

void World::dunes(const Place &at, fix surf, int32_t strand, Ground &out) const
{
	const Grid &g = *m_grid;
	const Column &c = out.column;
	if (c.biome == Biome::Snow || c.biome == Biome::Rock || c.biome == Biome::Tundra || c.biome == Biome::SeaIce)
		return;
	const Dir d = at.dir();
	const fix patch = clamp(HALF + fbm(at, m_code.seed_hash + DUNES + 1, m_meander / DUNE_PATCH, 2, HALF) * 3, 0, ONE);
	const fix sand = mul(std::max(alluvium(between(g.sediment, d)), ONE - hardness(d)), patch);
	const fix dry = clamp(div(-c.wet - DUNE_DRY, DUNE_DRIEST - DUNE_DRY), 0, ONE);
	// (only a desert's: steppe's grass holds its sand)
	const fix erg = c.biome == Biome::Desert ? mul(sand, smooth(dry)) : 0;
	fix fore = 0;
	if (surf > DUNE_SURF && out.terrain <= strand + FOREDUNE_BACK && hardness(d) < HALF && bySea(d))
		fore = mul(div(surf - DUNE_SURF, ONE - DUNE_SURF), ONE - div(toFix(std::max(0, out.terrain - strand)), toFix(FOREDUNE_BACK)));
	const fix amount = std::max(erg, fore);
	if (amount <= 0)
		return;
	const fix high = amount * DUNE_HIGH;
	fix dune; // (blocks, fixed: to a sixteenth on the ground, sprint 129; in whole blocks they were stairs)
	const int64_t tile = t_least > 0 ? blocksFine(t_least) : 0;
	if (tile * 2 >= toFix(DUNE_WAVE)) {
		// a far tile wider than half a wave: the field's mean, not its ridges
		dune = high / 2;
	} else {
		const Sphere::Spot spot = gridSphere().spot(d);
		const int64_t blocks = (int64_t)m_radius >> FRAC; // a radius, in blocks
		const fix sway = mul(fbm(at, m_code.seed_hash + DUNES, m_meander * 2, 2, HALF), DUNE_SWAY * 2);
		int64_t sum = 0;
		for (int k = 0; k < 3; k++) {
			const int32_t i = spot.cells[k];
			const fix wx = g.wind[0][i], wy = g.wind[1][i], wz = g.wind[2][i];
			const fix w = sqrt(mul(wx, wx) + mul(wy, wy) + mul(wz, wz));
			if (w <= 0)
				continue;
			// how far downwind, in blocks: the place against the wind's line
			const __int128 along = ((__int128)at.x * div(wx, w) + (__int128)at.y * div(wy, w) + (__int128)at.z * div(wz, w)) >> FRAC;
			const int64_t s = (int64_t)(along * blocks >> PLACE_FRAC);
			// its phase in its wave (0..1), swayed
			const fix t = (fix)((((int64_t)(s << FRAC) / DUNE_WAVE) + sway) & (ONE - 1));
			const fix h = t < DUNE_STOSS ? smooth(div(t, DUNE_STOSS)) : ONE - div(t - DUNE_STOSS, ONE - DUNE_STOSS);
			sum += (int64_t)h * spot.weights[k];
		}
		dune = mul((fix)(sum >> FRAC), high);
	}
	if (dune < ONE && amount < HALF)
		return;
	const int32_t before = out.terrain;
	out.setFine(out.fine() + (dune >> (FRAC - 4)));
	out.dune = std::max(0, out.terrain - before); // (its whole blocks, its sand's depth)
	out.bare = false;
	out.column.biome = erg >= fore ? Biome::Desert : Biome::Beach;
}

int32_t World::mareRelief(const Place &at) const
{
	const uint32_t seed = m_code.seed_hash;
	fix out = 0;
	// a ridge along the zero line of a noise, where a slower one lets it
	const fix w = fbm(at, seed + WRINKLE, m_meander / 8, 4, HALF);
	if (noise(at, seed + WRINKLE + 1, m_meander / 16) > 0) {
		const fix x = std::max<fix>(0, ONE - div(std::abs(w), ratio(4, 100)));
		out += mul(toFix(WRINKLE_M), mul(x, x));
	}
	// a rille: narrower, longer, rarer, cut down
	const fix r = fbm(at, seed + RILLE, m_meander / 8, 4, HALF);
	if (noise(at, seed + RILLE + 1, m_meander / 16) > ratio(35, 100)) {
		const fix x = std::max<fix>(0, ONE - div(std::abs(r), ratio(1, 100)));
		out -= mul(toFix(RILLE_M), smooth(x));
	}
	// a dome where a fine noise peaks, in a few fields of them
	const fix d = noise(at, seed + DOME, m_meander / 2);
	if (d > ratio(70, 100) && noise(at, seed + DOME + 1, m_meander / 8) > ratio(20, 100)) {
		const fix x = div(d - ratio(70, 100), ratio(30, 100));
		out += mul(toFix(DOME_M), smooth(x));
	}
	return floorInt(mul(out, m_metre));
}

bool World::rayed(const Place &at) const
{
	for (size_t k = 0; k < m_rayed.size(); k++) {
		const Crater &c = m_rayed[k];
		const int64_t d = chord(at, c.at);
		if (d >= 10 * c.radius || d == 0)
			continue;
		if (d < c.radius * 3 / 2)
			return true; // its bright ejecta, all round
		// streaks: a noise of the way out from it, so a streak runs straight
		// out; fewer the further, out to ten radii
		const Place way = placeOf((int64_t)at.x - c.at.x, (int64_t)at.y - c.at.y, (int64_t)at.z - c.at.z);
		const fix r = (fix)((d << FRAC) / c.radius);
		const fix streak = fbm(way, m_code.seed_hash + RAY + (uint32_t)k, 40, 3, HALF);
		if (streak > ratio(30, 100) + div(r - ratio(15, 10), toFix(30)))
			return true;
	}
	return false;
}

int32_t World::flexed(const Place &at) const
{
	const fix flexing = m_code.processes.flexing;
	if (flexing <= 0)
		return 0;
	const uint32_t seed = m_code.seed_hash;
	const fix amount = std::min<fix>(flexing, ONE);
	// Cracks: long double ridges along noises' zero lines, in several sets
	// that cross, each only where a slower noise lets it: harder flexing, more
	fix ridges = 0;
	static const int WAVES[] = { 16, 12, 8, 6 };
	const fix allowed = ratio(60, 100) - mul(amount, ratio(80, 100));
	for (int k = 0; k < 4; k++) {
		// (dying out over a stretch, not stopped dead at the gate's edge)
		const fix open = clamp(div(noise(at, seed + LINEA + k * 2 + 1, m_meander / 32) - allowed, ratio(10, 100)), 0, ONE);
		if (open <= 0)
			continue;
		const fix x = div(std::abs(fbm(at, seed + LINEA + k * 2, m_meander / WAVES[k], 3, HALF)), ratio(2, 100));
		if (x < ONE) // two crests with a trough down the crack
			ridges = std::max(ridges, mul(open, mul(toFix(4), mul(x, ONE - x))));
	}
	fix out = mul(toFix(RIDGE_M), ridges);
	// Chaos: under the hardest flexing, warm ice rose and broke the shell into
	// rafts tilted in a lower, jumbled matrix
	const fix strong = clamp((amount - HALF) * 2, 0, ONE);
	if (strong > 0) {
		const fix patch = mul(strong, clamp(div(fbm(at, seed + CHAOS, m_meander / 16, 3, HALF) - ratio(25, 100), ratio(5, 100)), 0, ONE));
		if (patch > 0) {
			const fix raft = fbm(at, seed + CHAOS + 1, m_meander * 2, 3, HALF);
			const fix jumble = raft > 0 ? mul(toFix(CHAOS_M), std::min<fix>(ONE, raft * 4)) : mul(toFix(CHAOS_M), raft) - toFix(CHAOS_M) / 2;
			out = mul(out, ONE - patch) + mul(jumble, patch);
		}
	}
	return floorInt(mul(out, m_metre));
}

static fix dotOf(const Dir &a, const Dir &b) { return mul(a.x, b.x) + mul(a.y, b.y) + mul(a.z, b.z); }

int32_t World::canyoned(const Place &at) const
{
	const Dir d = at.dir();
	fix deepest = 0;
	for (size_t k = 0; k < m_grid->canyons.size(); k++) {
		const Canyon &c = m_grid->canyons[k];
		const fix along = atan2(dotOf(d, c.way), dotOf(d, m_grid->rise));
		if (along <= c.from || along >= c.to)
			continue;
		const uint32_t seed = m_code.seed_hash + CANYON + (uint32_t)k;
		// wandering, and wide and narrow by turns; each end pinches out
		const fix off = std::abs(dotOf(d, c.pole) + fbm(d, seed, m_meander / 8, 3, HALF) / 40);
		const fix ends = std::min<fix>(ONE, div(std::min(along - c.from, c.to - along), ratio(15, 100)));
		const fix wide = mul(mul(c.half, ends), ratio(70, 100) + fbm(d, seed + 1, m_meander / 4, 3, HALF) / 2);
		if (wide <= 0 || off >= wide)
			continue;
		// steep walls round a flat floor
		deepest = std::max(deepest, mul(mul(c.depth, ends), smooth(std::min<fix>(ONE, div(wide - off, wide) * 3))));
	}
	return -floorInt(mul(deepest, m_height));
}

World::Terrain World::terrain(const Place &at, fix elevation) const
{
	const Grid &g = *m_grid;
	if (g.crater_stamp.empty())
		return { surface(elevation, at), 0 };
	// the pool's level, flat, from the flooded cells round the place (as a
	// lake's): read between cells it would slope and its edge would be the
	// cells' triangles
	const Sphere::Spot spot = gridSphere().spot(at.dir());
	fix level = INT32_MIN;
	for (int32_t i : spot.cells)
		if (g.mare[i] > 0)
			level = std::max(level, g.mare_level[i]);
	// the land as it was before the lava (the grid's cells hold it raised to
	// the level), without the young craters the grid holds, and the old
	// exactly, less what its cells say of them
	const fix lava = level == INT32_MIN ? 0 : between(g.mare, at);
	const fix young = between(g.crater_young, at);
	fix t = surface(elevation - lava - young, at) + craters(at, Age::Old) - mul(between(g.crater_stamp, at), m_height);
	int32_t mare = 0;
	// the lava filled what was lower than its level, so its shore follows the land
	if (level != INT32_MIN) {
		const int32_t top = floorInt(mul(level, m_height));
		if (toFix(top) > t) {
			mare = top - floorInt(t);
			// (set level: a whole block, flat)
			t = toFix(top);
			// and its own relief, fading in from the shore (rilles don't cut
			// through to the ground under it)
			const int32_t relief = std::max(mareRelief(at) * std::min(mare, 8) / 8, 1 - mare);
			mare += relief;
			t += toFix(relief);
		}
	}
	return { t + craters(at, Age::Young) + toFix(flexed(at) + canyoned(at)), mare };
}

// Deltas. A river carrying at least DELTA_FLOW times a river's least, over
// low land (under DELTA_LOW of elevation) into the sea, builds a fan of silt
// out into it: DELTA_WIDTHS of its widths (up to DELTA_MOST cells), as
// wide as it's long (DELTA_SPREAD across per along), a block or two over
// the water, marsh, and split into distributaries that wander out over it.
static const int64_t DELTA_FLOW = toFix(10);
static const int64_t DELTA_WIDTHS = 40;
static const fix DELTA_LOW = ratio(4, 100), DELTA_MOST = toFix(3), DELTA_SPREAD = ratio(110, 100);
static const uint32_t DELTAS = 409;

// A creek: a run drawn as water below a river's flow, from this share of it
// (the streams below the grid end on it, so it carries them on to a river)
static const int64_t CREEK_SHARE = 4;
// Far tiles: a run's drawn once it drains this many cells of rain per (tile
// in cells)², and a channel below the grid once its runs are this many tiles long
static const fix SHOWN = toFix(16);
static const int64_t STREAM_TILES = 24;
// Falls: a run's drop between profile points gathers into one step where
// it's at least FALL_LEAST blocks, no gentler than 1 in FALL_GRADE, over rock
// at least FALL_HARD hard (HARD)
static const int32_t FALL_LEAST = 4;
static const int64_t FALL_GRADE = 25;
static const fix FALL_HARD = ratio(45, 100);

bool World::drawn(int32_t c) const
{
	const Grid &g = *m_grid;
	return g.base[c] >= 0 && g.river_threshold != INT64_MAX && g.runoff[c] * CREEK_SHARE >= g.river_threshold;
}

void World::shapeRuns()
{
	const Grid &g = *m_grid;
	const Sphere &sphere = gridSphere();
	constexpr int NEAR = 8; // fractional bits of a position (ground()'s)
	m_runs.assign((size_t)g.size(), RunShape{});
	// each cell's river's outlet: a river system's character is its own, all
	// along it (one winds lazily, its neighbour on the same plain straighter)
	std::vector<int32_t> outlet((size_t)g.size());
	for (int32_t c : upstreamOrder(g.receiver))
		outlet[(size_t)c] = g.receiver[c] < 0 ? c : outlet[(size_t)g.receiver[c]];
	for (int32_t i = 0; i < g.size(); i++) {
		const int32_t r = g.receiver[i];
		if (r < 0 || !drawn(i))
			continue;
		RunShape &shape = m_runs[i];
		// A river's full width grows as √ of the flow (3 + 2√flow blocks on
		// the default planet); a larger planet's rivers drain more (its cells
		// are larger), so with the planet's size (in 64 bits; never wider
		// than a sixth of a cell, the land it drains between).
		// A creek (below a river's flow) is one to five blocks across, on any
		// planet: what drains a hillside, not a cell. A river grows from
		// there to its full width over its first few times the threshold,
		// so the channel doesn't jump where one becomes the other.
		// As wide as what it drains (riverWidth: the streams below the grid
		// by the same rule, so a stream grows on into its river), never wider
		// than a sixth of a cell, the land it drains between
		const int64_t cell = m_cell_blocks >> FRAC;
		const int64_t water = mulShift(g.discharge[i], cell * cell, FRAC);
		const int64_t width = std::min(riverWidth(water), m_cell_blocks / WIDEST);
		shape.width = width;
		// positions from the cell's centre, blocks to 1/256
		const Place from(sphere.centre(i));
		const auto offset = [&](int32_t c) {
			const Place p(sphere.centre(c));
			return std::array<int64_t, 3>{ blocksFine((int64_t)p.x - from.x) >> (FRAC - NEAR), blocksFine((int64_t)p.y - from.y) >> (FRAC - NEAR),
				blocksFine((int64_t)p.z - from.z) >> (FRAC - NEAR) };
		};
		const std::array<int64_t, 3> b = offset(r);
		const int64_t sx = b[0], sy = b[1], sz = b[2];
		const int64_t len2 = (sx * sx + sy * sy + sz * sz) >> NEAR;
		if (len2 == 0)
			continue;
		const int64_t len = std::max<int64_t>(1, (int64_t)isqrt((uint64_t)(len2 << NEAR))); // 1/256 blocks
		// How sharply it turns: a river on the flat wanders (a floodplain's
		// loops), one falling steeply barely does; by the run's fall over its
		// length, from MEANDER_FLAT to MEANDER_STEEP
		const int64_t fall = std::max<int64_t>(0, (int64_t)waterBlocks(g.filled[i]) - (g.base[r] < 0 ? 0 : waterBlocks(g.filled[r]))) << FRAC;
		shape.run = std::max<int64_t>(ONE, len << (FRAC - NEAR));
		const fix grade = (fix)std::min<int64_t>(ONE, (fall << FRAC) / shape.run);
		// and by its rock: soft banks give way and the loops grow, hard ones
		// hold the river to its line (MEANDER_HARD to MEANDER_SOFT of it)
		const fix banks = MEANDER_SOFT + mul(MEANDER_HARD - MEANDER_SOFT, hardness(from.dir()));
		fix wander_by = mul(ONE - smooth(clamp(div(grade - MEANDER_FLAT, MEANDER_STEEP - MEANDER_FLAT), 0, ONE)), banks);
		// Its kind (river_kind.h): braided where it's steep for what it
		// carries (braids(), sprint 112), cut into the rock, confined in its
		// valley or meandering on its own sediment; each its width, wander,
		// bars and banks
		// How the hills hold it: its valley's depth (the streams' valley at the
		// cell's scale, VALLEY_DEPTH · k_s · cell) against its width. A river
		// far smaller than its valley is held to it, and bends round its spurs;
		// one as wide as its valley's deep is on a plain of its own making
		const int64_t valley = mulShift(mulShift(VALLEY_DEPTH, std::max<fix>(0, m_amplifier->steepnesses()[(size_t)i]), FRAC), m_cell_blocks, FRAC);
		const int64_t deep = (valley << FRAC) / std::max<int64_t>(width, ONE); // fixed
		shape.confined = smooth(clamp(div((fix)std::clamp<int64_t>(deep - CONFINED_FROM, -ONE, toFix(1000)), CONFINED_TO - CONFINED_FROM), 0, ONE));
		const bool braid = braids(water, grade, m_radius, m_metre, glacial(i, (int64_t)waterBlocks(g.filled[i]) << FRAC));
		shape.kind = river::kindOf(braid, alluvium(g.sediment[i]), hardness(from.dir()), grade, shape.confined);
		shape.braided = shape.kind == river::Kind::Braided;
		const river::Look &look = river::look(shape.kind);
		shape.width = std::min<int64_t>(mulShift(width, look.width, FRAC), m_cell_blocks / WIDEST);
		// its meanders' sharpest turn: its kind's, as far as its grade and banks let it
		uint32_t own = (uint32_t)outlet[(size_t)i] * 0x9e3779b1u ^ m_code.seed_hash ^ 0x5bd1e995u;
		own ^= own >> 15;
		own *= 0x85ebca77u;
		own ^= own >> 13;
		// and its reaches': winding more here, straighter there, by a slow
		// noise along the land (a few cells a swing)
		const fix reach = clamp(HALF + fbm(from, m_code.seed_hash + RIVER_REACHES, m_meander / 3, 2, HALF) * 2, 0, ONE);
		const fix character = mul(RIVER_CHARACTER_LEAST + (fix)(own % (uint32_t)(RIVER_CHARACTER_SPREAD + 1)), REACH_LEAST + mul(REACH_MOST - REACH_LEAST, reach));
		// (a small river turns less: loops are built on a floodplain, by a
		// river with the water to build one; under SMALL wide it wanders)
		const fix size = clamp(div((fix)std::min<int64_t>(width, toFix(1000)), toFix(SMALL)), ratio(35, 100), ONE);
		const fix free = mul(mul(mul(look.turn, std::min<fix>(ONE, wander_by)), character), size);
		// held by the hills, it turns as its valley does, round the spurs
		// from either side, SPUR_TURN at most, a bend each SPUR of a cell
		const fix angle = free + mul(std::min<fix>(SPUR_TURN, free + SPUR_TURN / 2) - free, shape.confined);
		const int64_t loop = riverLoop(width) + mulShift(mulShift(m_cell_blocks, SPUR, FRAC) - riverLoop(width), shape.confined, FRAC);
		uint32_t hash = ((uint32_t)i * 0x9e3779b1u) ^ m_code.seed_hash;
		hash ^= hash >> 15;
		hash *= 0x85ebca77u;
		hash ^= hash >> 13;
		// (most loops lean downstream, as the water's push carries them; some up)
		const fix skew = (fix)(ratio(6, 100) + (fix)(hash % (uint32_t)ratio(9, 100))) * ((hash >> 24) % 5 == 0 ? -1 : 1);
		// The run bowed so it leaves and arrives along the way the river
		// runs through each end (halfway between the run before and this,
		// this and the next): runs share their direction where they meet,
		// and a river turns there in a curve, not a corner (a cubic
		// across the run, Hermite's, its end slopes those ways)
		const int64_t ux = from.x >> 16, uy = from.y >> 16, uz = from.z >> 16;
		const int64_t nx = (sy * uz - sz * uy) >> 14, ny = (sz * ux - sx * uz) >> 14, nz = (sx * uy - sy * ux) >> 14;
		const int64_t nl = std::max<int64_t>(1, (int64_t)isqrt((uint64_t)(((nx * nx + ny * ny + nz * nz) >> NEAR))) << (NEAR / 2));
		const auto slopeAt = [&](int32_t a, int32_t c) -> fix {
			if (a < 0 || c < 0)
				return 0;
			const std::array<int64_t, 3> f = offset(a), e = offset(c);
			const int64_t wx = e[0] - f[0], wy = e[1] - f[1], wz = e[2] - f[2];
			const int64_t wl = (int64_t)isqrt((uint64_t)((wx * wx + wy * wy + wz * wz) >> NEAR)) << (NEAR / 2);
			if (wl == 0)
				return 0;
			// the way through the end: this run's way and the other's, each a unit (fixed)
			const int64_t cl = (int64_t)isqrt((uint64_t)len2) << (NEAR / 2);
			const int64_t tx = (sx << FRAC) / cl + (wx << FRAC) / wl, ty = (sy << FRAC) / cl + (wy << FRAC) / wl, tz = (sz << FRAC) / cl + (wz << FRAC) / wl;
			const int64_t on = (tx * sx + ty * sy + tz * sz) / cl, off = (tx * nx + ty * ny + tz * nz) / nl;
			return on <= 0 ? 0 : (fix)std::clamp<int64_t>((off << FRAC) / on, -ONE, ONE);
		};
		shape.line = RiverLine({ shape.run, loop, angle, skew, slopeAt(m_upstream[i], i),
				slopeAt(r, g.base[r] < 0 ? -1 : g.receiver[r]), hash });
	}
}

Place World::unwarped(const Place &p) const
{
	// the column ground() warps onto p: at with at + warp(at) = p. Read once
	// at p the warp was off by its own change across it, up to 80 blocks on a
	// river's line, so valleys and streams missed the water; each read at the
	// last guess closes it (a third of a cell's waves two cells long: a few
	// steps to under a block)
	const auto warp = [&](const Place &at, int k) {
		const fix f = fbm(at, m_code.seed_hash + MEANDER + (uint32_t)k, m_meander / 2, 2, HALF) / 3
				+ fbm(at, m_code.seed_hash + MEANDER + 3 + (uint32_t)k, m_meander * 2, 2, HALF) / 16;
		return (int64_t)f * gridSphere().spacing() >> (2 * FRAC - PLACE_FRAC);
	};
	Place at = p;
	for (int step = 0; step < UNWARP_STEPS; step++) {
		int64_t w[3];
		for (int k = 0; k < 3; k++)
			w[k] = warp(at, k);
		at = placeOf((int64_t)p.x - w[0], (int64_t)p.y - w[1], (int64_t)p.z - w[2]);
	}
	return at;
}

void World::profileRuns()
{
	const Grid &g = *m_grid;
	const int32_t n = g.size();
	constexpr int P = PROFILE;
	m_profile.assign((size_t)n * (P + 1), 0);
	m_profiled = std::make_unique<std::once_flag[]>(n);
	// Each drawn run's level is a block under the network's own bed at its
	// start (linkHeight: the grid's heights, which the land is carved to: the
	// river cuts its way, ground()), never the finished land read there: that
	// was a full read of the ground at every run, most of making a world, and
	// matched the bed within a block or two at nine runs in ten (sprint 110)
	Step step(m_code.text, "river levels", n);
	std::vector<int32_t> bed(n, INT32_MAX);
	for (int32_t c = 0; c < n; c++)
		if (m_runs[c].run != 0 && drawn(c))
			bed[c] = (int32_t)(linkHeight(c, 0) >> FRAC);
	step.advance(n);
	// each node's level: a block under its bed, no higher than any drawn
	// run into it (upstream first: more drains through a cell than into it
	// from any one donor); a lake's is its water, the sea's 0
	const auto fixed = [&](int32_t c) -> std::optional<int32_t> {
		if (g.base[c] < 0)
			return 0;
		if (g.lake[c])
			return waterBlocks(g.filled[c]) - 1;
		return std::nullopt;
	};
	std::vector<int32_t> level(n, INT32_MAX);
	std::vector<int32_t> order;
	for (int32_t c = 0; c < n; c++)
		if (m_runs[c].run != 0 && drawn(c))
			order.push_back(c);
	std::sort(order.begin(), order.end(), [&](int32_t a, int32_t b) { return g.drained[a] != g.drained[b] ? g.drained[a] < g.drained[b] : a < b; });
	for (int32_t c : order) {
		const std::optional<int32_t> f = fixed(c);
		level[c] = f ? *f : std::max(0, std::min(level[c], bed[c] - 1)); // (never under the sea's level)
		const int32_t r = g.receiver[c];
		if (!fixed(r))
			level[r] = std::min(level[r], level[c]);
	}
	// and none lower than what it runs into: a lake or the sea standing higher
	// backs the water up the river to its level (downstream first)
	for (auto it = order.rbegin(); it != order.rend(); ++it) {
		const int32_t c = *it, r = g.receiver[c];
		const std::optional<int32_t> fr = fixed(r);
		level[c] = std::max(level[c], fr ? *fr : level[r]);
	}
	// each run's ends; the points between, profileRun
	for (int32_t c : order) {
		const int32_t r = g.receiver[c];
		const std::optional<int32_t> fr = fixed(r);
		const int32_t end = fr ? *fr : level[r];
		int32_t *out = &m_profile[(size_t)c * (P + 1)];
		out[0] = std::max(level[c], end);
		out[P] = end;
	}
}

// Along a run, from its ends (profileRuns) and what it runs over, never the
// land read along it (a full read at each point: the coarse planet's tiles
// touch nearly every run, and read them for most of their 9 s). A river's
// profile is concave, steeper toward its head; and where a harder bed
// crosses it the drop gathers at it, while the softer beds between are worn
// gentle: over hard enough rock, a step steep enough is drawn as a fall
// (ground()), so falls stand where the rock is hard, rapids where it's less
// so, and a soft plain's river runs smooth. The land's carved to it (ground()).
void World::profileRun(int32_t c) const
{
	constexpr int P = PROFILE;
	int32_t *out = &m_profile[(size_t)c * (P + 1)];
	const int64_t drop = (int64_t)out[0] - out[P];
	if (drop <= 0) {
		for (int j = 1; j < P; j++)
			out[j] = out[P];
		return;
	}
	// each piece's share of the drop: by how far up the run it is (twice at
	// the head what it is at the foot), and as hard as its bed is, squared
	// so the hardest beds take most of it
	fix share[P];
	int64_t all = 0;
	for (int j = 0; j < P; j++) {
		const Place mid = onRun(c, ratio(2 * j + 1, 2 * P));
		const fix bed = clamp(hardness(mid.dir()) + fbm(mid, m_code.seed_hash + RIVER_BEDS, m_meander * 4, 3, HALF) - HALF, 0, ONE);
		const fix up = ONE + ratio(P - j, P);
		share[j] = mul(up, ratio(1, 8) + mul(mul(bed, bed), 4 * ONE));
		all += share[j];
	}
	int64_t fallen = 0;
	for (int j = 1; j < P; j++) {
		fallen += share[j - 1];
		out[j] = out[0] - (int32_t)(drop * fallen / all);
	}
}

const int32_t *World::profile(int32_t c) const
{
	if (m_profile.empty() || m_runs[c].run == 0 || !drawn(c))
		return nullptr;
	std::call_once(m_profiled[c], [&] { profileRun(c); });
	return &m_profile[(size_t)c * (PROFILE + 1)];
}

int64_t World::linkHeight(int32_t c, fix t) const
{
	const Grid &g = *m_grid;
	const int32_t r = g.receiver[c];
	// (the streams' valley floors, where the land's cut from them; else the
	// grid's water, a lake's cells at its bed, not its surface: the valleys
	// running into it drown, so its shore is the land's, bays up them and
	// spurs between)
	const auto height = [&](int32_t i) -> int64_t {
		if (m_streams)
			return m_streams->floor(i);
		return g.base[i] < 0 ? 0 : (int64_t)std::max<fix>(0, g.lake[i] ? std::min(g.eroded[i], g.filled[i]) : g.filled[i]) * m_height >> FRAC;
	};
	const int64_t a = height(c), b = r < 0 ? a : height(r);
	return a + mulShift(b - a, t, FRAC);
}

int64_t World::gridHeight(const Place &p) const
{
	return (int64_t)std::max<fix>(0, between(m_grid->filled, p)) * m_height >> FRAC;
}

fix World::glacial(int32_t c, int64_t height) const
{
	const fix e = (fix)std::clamp<int64_t>((height << FRAC) / std::max<int64_t>(1, m_height), 0, toFix(8));
	const fix cold = heatOfCelsius(GLACIAL_BELOW) - (m_grid->heat[c] - mul(e, LAPSE));
	return smooth(clamp(cold * 4, 0, ONE));
}

Place World::onRun(int32_t c, fix t) const
{
	const Sphere &sphere = gridSphere();
	const Place a(sphere.centre(c)), b(sphere.centre(m_grid->receiver[c]));
	const int64_t sx = (int64_t)b.x - a.x, sy = (int64_t)b.y - a.y, sz = (int64_t)b.z - a.z;
	const auto along = [&](fix u) {
		return placeOf((int64_t)a.x + mulShift(sx, u, FRAC), (int64_t)a.y + mulShift(sy, u, FRAC), (int64_t)a.z + mulShift(sz, u, FRAC));
	};
	// (a dry body's runs are never shaped: straight between the centres)
	if (m_runs.empty() || m_runs[c].run == 0)
		return along(t);
	// t along the line's own length: its point, x along the run and y across
	const RunShape &shape = m_runs[c];
	const RiverLine::At p = shape.line.at(t);
	const Place on = along((fix)std::clamp<int64_t>((p.x << FRAC) / shape.run, -ONE, 2 * ONE));
	// across the run (run × up, as ground() reads it), the offset in place units
	const int64_t ux = on.x >> 16, uy = on.y >> 16, uz = on.z >> 16;
	const Dir n = normalise(((sy >> 8) * uz - (sz >> 8) * uy), ((sz >> 8) * ux - (sx >> 8) * uz), ((sx >> 8) * uy - (sy >> 8) * ux));
	const int64_t by = (int64_t)(((__int128)p.y << PLACE_FRAC) / m_radius);
	return placeOf((int64_t)on.x + mulShift(by, n.x, FRAC), (int64_t)on.y + mulShift(by, n.y, FRAC), (int64_t)on.z + mulShift(by, n.z, FRAC));
}

void World::deltas()
{
	const Grid &g = *m_grid;
	const Sphere &sphere = gridSphere();
	m_delta_at.assign((size_t)g.size(), -1);
	std::vector<int64_t> flow_at((size_t)g.size(), 0);
	for (int32_t i = 0; i < g.size(); i++) {
		const int32_t r = g.receiver[i];
		if (!g.river(i) || g.lake[i] || r < 0 || g.base[r] >= 0 || g.lake[r] || g.base[i] > DELTA_LOW)
			continue;
		const int64_t flow = (g.drained[i] << FRAC) / g.river_threshold;
		if (flow < DELTA_FLOW || m_deltas.size() >= INT16_MAX)
			continue;
		Delta d;
		d.apex = Place(sphere.centre(i));
		d.hash = plates::mix((uint32_t)i, DELTAS, m_code.seed_hash);
		// seaward: toward the cell it runs into, in the tangent plane
		const Dir up = sphere.centre(i), to = sphere.centre(r);
		fix v[3] = { to.x - up.x, to.y - up.y, to.z - up.z };
		const fix in = mul(v[0], up.x) + mul(v[1], up.y) + mul(v[2], up.z);
		v[0] -= mul(in, up.x); v[1] -= mul(in, up.y); v[2] -= mul(in, up.z);
		const fix l = sqrt(mul(v[0], v[0]) + mul(v[1], v[1]) + mul(v[2], v[2]));
		if (l <= 0)
			continue;
		for (int k = 0; k < 3; k++)
			d.sea[k] = div(v[k], l);
		d.side[0] = mul(up.y, d.sea[2]) - mul(up.z, d.sea[1]);
		d.side[1] = mul(up.z, d.sea[0]) - mul(up.x, d.sea[2]);
		d.side[2] = mul(up.x, d.sea[1]) - mul(up.y, d.sea[0]);
		const int64_t root = sqrtWide64(flow);
		const int64_t cell = m_cell_blocks >> FRAC;
		d.width = std::min(riverWidth(mulShift(g.discharge[i], cell * cell, FRAC)), m_cell_blocks / WIDEST);
		d.radius = std::min(d.width * DELTA_WIDTHS, mulShift(m_cell_blocks, DELTA_MOST, FRAC));
		d.arms = 3 + (int)std::min<int64_t>(3, root >> FRAC >> 1);
		const int16_t k = (int16_t)m_deltas.size();
		m_deltas.push_back(d);
		// the cells it reaches (the bigger river's where two would)
		const int64_t reach = d.radius + 2 * m_cell_blocks;
		for (int32_t c : sphere.around(i, [&](int32_t c) { return blocksFine(chord(Place(sphere.centre(c)), d.apex)) <= reach; }))
			if (flow > flow_at[c]) {
				flow_at[c] = flow;
				m_delta_at[c] = k;
			}
	}
}

void World::delta(const Place &at, Ground &out, bool arms) const
{
	// (a river or a lake already here keeps its water: the fan's built round them)
	if (m_delta_at.empty() || out.kind == Water::Lake || out.kind == Water::River)
		return;
	const int16_t k = m_delta_at[cell(at)];
	if (k < 0)
		return;
	const Delta &d = m_deltas[k];
	// where it is from the apex: along the fan and across it, blocks (fixed)
	const int64_t v[3] = { blocksFine((int64_t)at.x - d.apex.x), blocksFine((int64_t)at.y - d.apex.y), blocksFine((int64_t)at.z - d.apex.z) };
	const int64_t along = (v[0] * d.sea[0] + v[1] * d.sea[1] + v[2] * d.sea[2]) >> FRAC;
	const int64_t across = (v[0] * d.side[0] + v[1] * d.side[1] + v[2] * d.side[2]) >> FRAC;
	// the fan: a lobe round a point part way out, its edge wandering by noise
	// (a bird's foot where the arms push out, a cuspate front between)
	const int64_t mid = d.radius / 4;
	const int64_t ox = (along - mid) >> 8, oy = across >> 8;
	const int64_t dist = (int64_t)isqrt((uint64_t)(ox * ox + oy * oy)) << 8;
	const fix lobe = fbm(at, m_code.seed_hash + DELTAS, m_meander * 2, 3, HALF);
	const int64_t reach = d.radius * 3 / 4 + mulShift(d.radius, lobe / 2, FRAC);
	if (dist >= reach)
		return;
	// (how far out, 0 in the middle, 1 at the fan's edge; and from the apex)
	const fix rim = (fix)std::min<int64_t>(ONE, (dist << FRAC) / std::max<int64_t>(1, reach));
	const fix out_by = (fix)std::clamp<int64_t>((along << FRAC) / std::max<int64_t>(1, d.radius), 0, ONE);
	// its top: a block or two over the sea, shoaling under it at the rim
	const int32_t top = rim < ratio(90, 100) ? 1 + (rim < HALF) : roundInt(mul(toFix(-3), div(rim - ratio(90, 100), ratio(10, 100))));
	if (out.terrain >= top && out.terrain > 2)
		return; // (higher ground, as the land was)
	if (!arms) {
		if (top > out.terrain) {
			out.setLevel(top);
			if (out.kind == Water::Sea && out.terrain >= out.water)
				out.kind = Water::None;
		}
		return;
	}
	if (out.kind != Water::None && out.kind != Water::Sea)
		return;
	// the distributaries: from the apex out at their own angles, swinging as they go
	for (int a = 0; a < d.arms; a++) {
		const uint32_t h = plates::mix((uint32_t)a, d.hash, DELTAS);
		// (an arm's angle across the fan, as across per along, to the fan's own spread)
		const fix slope = mul(DELTA_SPREAD, ratio(85, 100)) * (2 * a + 1 - d.arms) / d.arms + (fix)((h & 0x3fff) - 0x2000);
		const fix swing = fbm(at, h, m_meander * 3, 2, HALF);
		const int64_t line = mulShift(std::max<int64_t>(0, along), slope + swing / 3, FRAC);
		// (narrower than the river by how many it's split into, and narrowing out)
		const int64_t half = std::max<int64_t>(toFix(1), mulShift(d.width / 6, ONE - out_by / 2, FRAC));
		// (from the apex, round where they start)
		const int64_t off = std::abs(across - line), behind = std::max<int64_t>(0, -along);
		if ((behind >> 8) * (behind >> 8) + (off >> 8) * (off >> 8) < (half >> 8) * (half >> 8)) {
			out.atMost(-1 - (out_by < HALF));
			out.water = 0;
			out.kind = Water::River;
			out.column.biome = Biome::Marsh;
			return;
		}
	}
	if (out.kind == Water::None && m_code.processes.life && out.column.heat > MARSH_COLD && out.terrain <= 2) {
		// between them, reeds and standing pools
		out.column.biome = Biome::Marsh;
		if (fbm(at, m_code.seed_hash + MARSH_POOLS, m_meander * 16, 3, HALF) > ratio(32, 100)) {
			out.water = out.terrain;
			out.setLevel(out.terrain - 1);
			out.kind = Water::Lake;
		}
	}
}

Ground World::ground(const Place &at, fix sun) const
{
	const Grid &g = *m_grid;
	const Sphere &sphere = gridSphere();
	Column c = column(at, sun);
	const Terrain land = terrain(at, c.elevation);
	const int32_t mare = land.mare;
	Ground out{ floorInt(land.top), 0, Water::None, c, 0 };
	out.frac = (land.top - toFix(out.terrain)) >> (FRAC - 4);
	out.mare = mare;
	// a lifeless body's dust is dark where lava lies (the column's own guess is the cells')
	if (!m_code.processes.life)
		out.column.biome = bareBiome(at.dir(), mare > 0 && !rayed(at));
	// volcanoes stand on the land (or rise from the sea floor to islands)
	const Volcanic vol = volcanic(at, m_code.processes.water ? c.wet : -ONE);
	const int32_t raise = vol.raise, floor = vol.floor;
	if (raise > 0)
		out.terrain += raise;
	// a young lava plain over the land (not the sea's floor), bare where it's
	// the youngest's
	if (vol.plain > 0 && out.terrain >= 1) {
		out.terrain += vol.plain;
		if (vol.fresh && m_code.processes.life)
			out.column.biome = Biome::Rock;
	}
	if (floor != INT32_MIN) {
		out.atLeast(floor);
		if (vol.lava != INT32_MIN && vol.lava > out.terrain && vol.lava > 1) {
			out.water = vol.lava; // an active crater: a lava lake
			out.kind = Water::Lava;
			return out;
		}
		if (vol.pool != INT32_MIN && vol.pool > out.terrain && vol.pool > 1) {
			out.water = vol.pool; // a crater lake
			out.kind = Water::Lake;
			return out;
		}
	}
	const fix surf = m_code.processes.water ? between(g.surf, at.dir()) : 0;
	const int32_t strand = BEACH_TOP + floorInt(surf * BERM);
	if (!m_code.processes.water)
		return out; // no water: its basins stand dry
	// a hard coast rises as a cliff: the land's first metres stood up three
	// times as steep, to CLIFF_M over the sea (so inland it's only lifted by
	// that, and the lift fades where the rock softens: no steps)
	if (out.terrain >= 1) {
		const int32_t cliff = std::max(CLIFF_MIN, floorInt(mul(toFix(CLIFF_M), m_metre)));
		const fix hard = clamp(div(hardness(at.dir()) - ratio(40, 100), ratio(40, 100)), 0, ONE);
		out.setFine(out.fine() + (hard * std::min(out.terrain * 3, cliff) >> (FRAC - 4)));
	}
	// the beach is the strand: a coastal plain past a few blocks over the
	// sea is the land's biome (rivers' and lakes' strands come below)
	if (out.column.biome == Biome::Beach && out.terrain > strand && m_code.processes.life)
		out.column.biome = classify(ratio(3, 100), out.column.heat, out.column.wet, out.column.season);
	if (out.terrain >= 1 && m_code.processes.life)
		dunes(at, surf, strand, out);
	if (out.terrain < 0) {
		out.kind = Water::Sea;
		out.water = 0;
	}
	delta(at, out, false);

	// Lakes: the grid's lake mask, between cell centres. Inside the outline the
	// floor drops under the lake's level; on the rim the ground holds it in.
	// Lakes and rivers are read at a place a little way off, by smooth noise
	// (no steeper than this: steeper, the warp folds and a wide river breaks
	// into pools): alone, lakes' outlines would
	// be the cells' triangles and rivers the straight runs between centres.
	// Both use the same warp, so rivers still run into their lakes.
	constexpr int NEAR = 8; // fractional bits of a river position here (below)
	std::array<int64_t, 3> wander; // the warp in blocks, to 1/256
	Place warped = at;
	{
		std::array<int64_t, 3> w;
		for (int k = 0; k < 3; k++) {
			// a third of a cell in waves two cells long, a sixteenth in waves half a cell long
			const fix f = fbm(at, m_code.seed_hash + MEANDER + (uint32_t)k, m_meander / 2, 2, HALF) / 3
					+ fbm(at, m_code.seed_hash + MEANDER + 3 + (uint32_t)k, m_meander * 2, 2, HALF) / 16;
			// (f cells, at a place's precision: as unwarped() takes it back off)
			w[k] = (int64_t)f * sphere.spacing() >> (2 * FRAC - PLACE_FRAC);
			wander[k] = mulShift(f, m_cell_blocks, FRAC) >> (FRAC - NEAR);
		}
		warped = placeOf((int64_t)at.x + w[0], (int64_t)at.y + w[1], (int64_t)at.z + w[2]);
	}
	const Sphere::Spot spot = sphere.spot(warped.dir());
	fix mask = 0;
	for (int k = 0; k < 3; k++)
		mask += g.lake[spot.cells[k]] ? spot.weights[k] : 0;
	if (mask > 0)
		mask += fbm(at, m_code.seed_hash + SHORE + 1, m_meander * 4, 3, HALF) / 4;
	// a lake's level, from its cells here or beside them: the water may reach
	// a cell past its outline, as far as the ground under its level does (the
	// fill holds the cells round a lake above it, but where it spills)
	int32_t level = INT32_MIN;
	for (int32_t i : spot.cells) {
		if (g.lake[i])
			level = std::max(level, waterBlocks(g.lake_level[i]));
		for (const int32_t *p = sphere.neighboursBegin(i); p != sphere.neighboursEnd(i); p++)
			if (g.lake[*p])
				level = std::max(level, waterBlocks(g.lake_level[*p]));
	}
	if (level != INT32_MIN) {
		// The shore is where the land itself dips under the level: its bays,
		// points and islands are the ground's, not the cells' triangles. The
		// core is water whatever (a lake's there by the grid), deepening from
		// the shore.
		// (the sea beside a lake stays the sea)
		const bool core = mask >= ratio(3, 4), below = out.terrain < level && out.kind != Water::Sea;
		if (core || below) {
			const int32_t depth = 1 + roundInt(mul(clamp(mask - HALF, 0, HALF), toFix(12)));
			out.atMost(level - depth);
			out.water = level;
			out.kind = Water::Lake;
		} else {
			// a soft shore is a strand of sand round the water (sprint 97)
			if (m_code.processes.life && out.terrain <= level + 1 && hardness(at.dir()) < HALF)
				out.column.biome = Biome::Beach;
		}
	}

	// Rivers: the nearest river segment within reach of this column, from
	// the cells within three spacings of it. Positions are blocks from this
	// column, straight through the planet (this near, the same as along it),
	// to 1/256 of a block: three spacings on a large planet are tens of
	// thousands of blocks, whose squares wouldn't fit 64 bits at 1/65 536.
	const int64_t reach = 3 * m_cell_blocks + toFix(4);
	const auto offset = [&](const Dir &d) {
		const Place c(d);
		const auto along = [&](int64_t u) { return blocksFine(u) >> (FRAC - NEAR); };
		return std::array<int64_t, 3>{ along((int64_t)c.x - at.x) - wander[0], along((int64_t)c.y - at.y) - wander[1],
			along((int64_t)c.z - at.z) - wander[2] };
	};
	int64_t best_gap = INT64_MAX; // blocks, fixed (64 bits: a far segment's gap doesn't fit 32)
	int64_t next_gap = INT64_MAX; // the next nearest run's: where two meet, the bend's inside is rounded
	int32_t best_level = 0, best_part = 16; // its water's top node, and the sixteenths of it filled
	int64_t best_half = 0;
	int64_t best_dist = 0;
	int64_t best_bar = 0; // how wide the point bar is here (blocks, fixed)
	int64_t best_flow = 0; // the nearest run's flow (1 a river's least)
	int32_t best_pool = 0; // how much deeper the bed is in a fall's plunge pool
	int64_t best_surface = 0; // its water's top, unrounded (blocks over the sea, fixed)
	fix best_t = 0;           // how far down its run
	fix best_grade = 0;    // how steeply it runs there (rise over run)
	int best_bend = 0; // the column's side of the bend: 1 inside (a bar), −1 outside (a cut bank), 0 on a straight
	bool best_braided = false;
	river::Kind best_kind = river::Kind::Confined;
	bool best_barred = false; // this bend's one with a point bar
	int32_t best_along = 0, best_across = 0, best_run = -1; // blocks along and across the nearest run's line
	// (in a lake or the sea, the river is the water there: no channel, no banks)
	const bool open = out.kind != Water::Lake && out.kind != Water::Sea;
	// a far tile's width (blocks, fixed; 0 for a block), and the least a run
	// drains to be drawn on it: SHOWN cells of rain per tile's area in cells
	const int64_t tile = t_least > 0 ? blocksFine(t_least) : 0;
	const int64_t cells = tile > 0 ? (tile << FRAC) / std::max<int64_t>(m_cell_blocks, 1) : 0; // tile in cells, fixed
	// (never a creek: on a smooth slope the grid's runs lie parallel, a herringbone a map never shows)
	const int64_t shown = std::max<int64_t>(g.river_threshold, mulShift(mulShift(cells, cells, FRAC), SHOWN, FRAC));
	for (int32_t i : sphere.around(cell(at), [&](int32_t k) {
			return open && blocksFine(chord(Place(sphere.centre(k)), at)) <= reach; })) {
		int32_t r = g.receiver[i];
		// (a run from one lake cell to another is under the lake: none)
		if (!open || !drawn(i) || r < 0 || (g.lake[i] && g.lake[r]) || m_runs[i].run == 0)
			continue;
		const std::array<int64_t, 3> a = offset(sphere.centre(i)), b = offset(sphere.centre(r));
		const int64_t sx = b[0] - a[0], sy = b[1] - a[1], sz = b[2] - a[2];
		const int64_t len2 = (sx * sx + sy * sy + sz * sz) >> NEAR;
		if (len2 == 0)
			continue;
		// closest point on the segment to the origin (this column)
		const int64_t along = -((a[0] * sx + a[1] * sy + a[2] * sz) >> NEAR);
		fix t = (fix)std::clamp<int64_t>((along << FRAC) / len2, 0, ONE);
		const int64_t px = a[0] + ((sx * t) >> FRAC), py = a[1] + ((sy * t) >> FRAC), pz = a[2] + ((sz * t) >> FRAC);
		const RunShape &shape = m_runs[i];
		const int64_t flow = (g.drained[i] << FRAC) / g.river_threshold; // 1 = a river
		// Far tiles (World::Coarse) draw the network as a map does: a run that
		// drains enough for the tile's size, at least a tile wide
		// so every tile it crosses shows it (alone, a river narrower than a
		// tile was missed by most of the tiles it crossed: few rivers, dashed)
		if (tile > 0 && g.drained[i] < shown)
			continue;
		const int64_t width = shape.width, half = t_widened ? std::max(width / 2, tile * 40 / 100) : width / 2;
		int bend = 0;
		int64_t bar = 0;
		int32_t run_along = 0, run_across = 0, loop = 0;
		int64_t dist = (int64_t)isqrt((uint64_t)(px * px + py * py + pz * pz)) << (FRAC - NEAR);
		{
			const int64_t len = std::max<int64_t>(1, (int64_t)isqrt((uint64_t)(len2 << NEAR))); // 1/256 blocks
			// across: the column against the run's side (run × up, the column's own up)
			const int64_t ux = at.x >> 16, uy = at.y >> 16, uz = at.z >> 16;
			const int64_t nx = (sy * uz - sz * uy) >> 14, ny = (sz * ux - sx * uz) >> 14, nz = (sx * uy - sy * ux) >> 14;
			const int64_t across = ((a[0] * nx + a[1] * ny + a[2] * nz) / len) << (FRAC - NEAR);
			// and along it from its start (blocks, fixed; past either end too)
			const int64_t x = (along << FRAC) / len;
			// the nearest point of its line (square to the line, not across
			// the run: the river doesn't swell where it runs steeply across)
			const RiverLine::Near n = shape.line.nearest(x, -across);
			t = n.t;
			dist = n.dist;
			run_along = (int32_t)(n.along >> FRAC);
			run_across = (int32_t)(n.across >> FRAC);
			loop = n.loop;
			// inside a bend the water slows and lays its load down (a bar,
			// widest where it turns sharpest); outside it cuts the bank
			bend = n.curve == 0 || n.across == 0 ? 0 : (n.curve > 0) == (n.across > 0) ? 1 : -1;
			bar = mulShift(width, std::abs(n.curve), FRAC);
		}
		if (dist - half >= best_gap) {
			next_gap = std::min(next_gap, dist - half);
		} else {
			next_gap = best_gap;
			best_gap = dist - half;
			best_half = half;
			best_dist = dist;
			best_bar = bar;
			best_bend = bend;
			best_braided = shape.braided;
			best_kind = shape.kind;
			{
				// (a kind's share of its bends barred, bend by bend)
				uint32_t h = ((uint32_t)i * 0x9e3779b1u) ^ ((uint32_t)loop * 0x85ebca77u) ^ m_code.seed_hash;
				h ^= h >> 15;
				h *= 0x2c1b3c6du;
				h ^= h >> 12;
				best_barred = (fix)(h & (ONE - 1)) < river::look(shape.kind).bars;
			}
			best_along = run_along;
			best_across = run_across;
			best_run = i;
			// the run's profile (profileRuns), between its points
			const int32_t *profile = World::profile(i);
			const int64_t along_points = (int64_t)t * PROFILE;
			const int j = (int)std::min<int64_t>(PROFILE - 1, along_points >> FRAC);
			const fix within = (fix)(along_points - ((int64_t)j << FRAC));
			best_grade = (fix)std::clamp<int64_t>(((int64_t)std::max(0, profile[j] - profile[j + 1]) << (2 * FRAC)) /
					std::max<int64_t>(ONE, shape.run / PROFILE), 0, toFix(4));
			// Falls: where the run drops steeply over hard rock, the drop isn't a
			// ramp but a step at a lip of the harder bed: level above it, a
			// plunge pool below (the walls cut back to the lower water make the
			// gorge). On soft rock or a gentler drop, a ramp: rapids.
			const int32_t drop = profile[j] - profile[j + 1];
			const int64_t piece = std::max<int64_t>(ONE, shape.run / PROFILE) >> FRAC; // blocks
			const fix hard = mul(HARD[(int)g.province[i]], ONE - alluvium(g.sediment[i]));
			if (drop >= FALL_LEAST && hard >= FALL_HARD && (int64_t)drop * FALL_GRADE >= piece) {
				uint32_t h = ((uint32_t)i * 0x9e3779b1u) ^ ((uint32_t)j * 0x85ebca77u) ^ m_code.seed_hash;
				h ^= h >> 15;
				const fix lip = ratio(25, 100) + (fix)(h % (HALF + 1));
				best_level = std::max<int32_t>(0, within < lip ? profile[j] : profile[j + 1]);
				best_part = 16;
				best_surface = toFix(best_level + 1);
				// (the pool: a few blocks past the foot, as deep as a third of the fall)
				const int64_t past = (int64_t)(within - lip) * piece >> FRAC; // blocks
				best_pool = within >= lip && past < (int64_t)drop * 2 ? drop / 3 : 0;
			} else {
				// a ramp: the surface down it to a sixteenth (a whole block at a time, it
				// stepped: a staircase of level pools)
				const int64_t level = std::max<int64_t>(0, lerp(toFix(profile[j]), toFix(profile[j + 1]), within));
				const WaterTop top = waterTop(level);
				best_level = top.node;
				best_part = top.part;
				best_surface = level + ONE;
				best_pool = 0;
			}
			best_flow = flow;
			best_t = t;
		}
	}
	// Where runs meet at an angle, each alone a band with round ends, the
	// bend's outside is round and its inside a notch: the two distances'
	// smooth minimum fills the inside with a curve about a channel wide
	if (next_gap != INT64_MAX && best_gap != INT64_MAX) {
		const int64_t k = std::max<int64_t>(toFix(2), 2 * best_half);
		const int64_t h = std::max<int64_t>(0, k - (next_gap - best_gap));
		const int64_t in = (h * h / k) / 4;
		best_gap -= in;
		best_dist = std::max<int64_t>(0, best_dist - in);
	}
	// a point bar: inside a bend, as wide as the river, at the water's level
	// (gravel and sand: a beach of the river's)
	if (best_gap != INT64_MAX) {
		out.river_width = 2 * best_half;
		out.river_dist = best_dist;
		out.river_level = best_level;
		out.river_slope = best_grade;
		out.river_bend = (int8_t)best_bend;
		out.river_braided = best_braided;
		out.river_cell = best_run;
		out.river_along = best_along;
		out.river_t = best_t;
		// (as far as its banks: past them, a stream's or none, never a river's far off)
		if (best_gap < toFix(BANK)) {
			out.surface = best_surface;
			// (its banks' lip: their top's a block over the node at its lip's height)
			out.brim = std::max<int64_t>(0, toFix(best_level + river::look(best_kind).lip + 1) - best_surface);
		}
	}
	// a braided river's bars: islands at its water's level, among its channels
	bool braid_bar = false;
	if (best_braided && tile == 0 && best_gap != INT64_MAX && best_dist + ONE < best_half) {
		// (laid along the flow: BRAID_LONG times as long as they're wide)
		const int32_t wave = (int32_t)std::max<int64_t>(4, mulShift(2 * best_half, BRAID_BAR, FRAC) >> FRAC);
		braid_bar = value3(best_along, best_across * BRAID_LONG, best_run, m_code.seed_hash + BRAIDS, wave) > BRAID_DRY;
	}
	if (best_bend > 0 && best_barred && best_dist >= best_half && best_dist < best_half + best_bar && out.kind == Water::None &&
			out.terrain > best_level) {
		out.river_bar = true;
		out.setLevel(best_level);
		if (m_code.processes.life)
			out.column.biome = Biome::Beach;
	} else if (best_gap < toFix(BANK)) {
		if (braid_bar) {
			out.river_bar = true;
			out.setLevel(best_level);
			out.kind = Water::None;
		} else if (best_dist < best_half) {
			// the channel: a bed under the water, deepest mid-stream
			int32_t depth = 1 + (int32_t)std::min<int64_t>(3, (((best_half - best_dist) >> 1) + HALF) >> FRAC);
			// (counted down from its surface, not its top node: under a node only part
			// full, a block lower, so the water's never thinner than its depth)
			out.atMost(best_level - depth - best_pool - (best_part < 16));
			if (out.kind == Water::None || best_level > out.water) {
				out.water = best_level;
				out.water_part = best_part;
				out.kind = Water::River;
			}
		} else if (out.terrain < best_level + river::look(best_kind).lip) {
			// the bank holds the river in, its lip over the water its kind's
			out.setLevel(best_level + river::look(best_kind).lip);
		}
	}
	// The ground beside a run slopes down to it: where the land stands over
	// its water, it's cut back to banks rising from the lip at its kind's
	// slope, twice that on a bend's outside, where the water cuts (the
	// river's cut into the land; the land never holds it up)
	if (best_gap != INT64_MAX && best_dist >= best_half && out.kind == Water::None) {
		const int64_t out_from = std::min<int64_t>(best_dist - best_half, toFix(1 << 14));
		const fix bank = river::look(best_kind).bank * (best_bend < 0 ? 2 : 1);
		// (in 64 bits: a far column times a steep bank passes a fix)
		// (in sixteenths: the bank's a slope, not steps)
		const int64_t rise = std::min<int64_t>(mulShift(out_from, bank, FRAC) >> (FRAC - 4), 1 << 24);
		out.setFine(std::min<int64_t>(out.fine(), (int64_t)(best_level + river::look(best_kind).lip) * 16 + 8 + rise));
	}
	// Streams: the wet channels below the grid's rivers, on their own beds
	// (none through a cone: it stands on what they drained; on a far tile,
	// only a level whose channels are long next to the tile)
	if (raise <= 0 && floor == INT32_MIN && out.kind == Water::None && out.terrain > 1 && best_gap > toFix(BANK))
		if (const Streams::Read *stream = streamsRead(at)) {
			const bool shown = stream->level >= 0 && (m_streams->spacing(stream->level) << FRAC) >= tile * STREAM_TILES;
			const bool sinks = stream->width < KARST_STREAM && karst(at, out.column.wet) > HALF;
			// (its water's height is the land's kind, a surface: a level is a node's, its surface half a block over)
			const int64_t bed = std::clamp<int64_t>(stream->bed, INT32_MIN / 2, INT32_MAX / 2) - HALF;
			const WaterTop top = waterTop(bed);
			const int32_t level = top.node;
			if (shown && !sinks && level > 1) {
				out.water = level;
				out.water_part = top.part;
				out.surface = bed + ONE;
				out.stream = true;
				out.brim = stream->freeboard;
				out.atMost(level - 1 - (top.part < 16)); // (a block deep at least)
				out.kind = Water::River;
			}
		}
	// sinkholes in a limestone platform's dry ground
	if (out.kind == Water::None && out.terrain > 1)
		out.setFine(std::max(16 + 8, out.fine() - 16 * dolines(at, karst(at, out.column.wet))));
	// Landforms: where water has left the ground. Marsh and floodplain only
	// over what grows (the biome's climate kept beneath: a cold marsh is
	// still not a jungle's); a pan whatever (it's low, often by the sea's level).
	if (m_code.processes.life && out.kind == Water::None) {
		const bool grown = grows(out.column.biome);
		// a pan's floor: the ground under where its water stood, so its edge
		// runs round the basin's own hollows and spurs, not the cells'
		// triangles (as a lake's shore, a cell past its outline at most)
		bool pan = false;
		if (!g.pan.empty()) {
			const Sphere::Spot spot = sphere.spot(at.dir());
			int32_t stood = INT32_MIN;
			fix mask = 0; // how much of a pan's this is
			for (int k = 0; k < 3; k++)
				mask += g.pan[spot.cells[k]] ? spot.weights[k] : 0;
			for (int32_t i : spot.cells) {
				if (g.pan[i])
					stood = std::max(stood, waterBlocks(g.lake_level[i]));
				for (const int32_t *p = sphere.neighboursBegin(i); p != sphere.neighboursEnd(i); p++)
					if (g.pan[*p])
						stood = std::max(stood, waterBlocks(g.lake_level[*p]));
			}
			if (stood != INT32_MIN) {
				// its floor's flat: what stood over the water's level is worn
				// down to it, less toward the pan's edge, where the land rises
				out.setFine(std::min(out.fine(), stood * 16 + 8 + (mul(ONE - smooth(mask), toFix(PAN_EDGE)) >> (FRAC - 4))));
				pan = out.terrain <= stood + roundInt(fbm(at, m_code.seed_hash + MARSH_POOLS + 2, m_meander * 8, 3, HALF) * 2);
			}
		}
		const int32_t over_water = best_gap == INT64_MAX ? INT32_MAX : out.terrain - best_level;
		const bool by_river = best_flow >= FLOODPLAIN_FLOW && best_gap < best_half * FLOODPLAIN_WIDTHS;
		// marsh: low, wet ground built of silt (a delta, a coast's flats), or
		// the lowest of a floodplain, its backswamps, in patches
		const bool lowland = out.terrain <= MARSH_TOP && alluvium(between(g.sediment, at.dir())) > MARSH_SILT + fbm(at, m_code.seed_hash + MARSH_POOLS + 3, m_meander * 4, 3, HALF) / 6;
		const bool backswamp = by_river && over_water <= 1 && fbm(at, m_code.seed_hash + MARSH_POOLS + 1, m_meander * 4, 3, HALF) > 0;
		if (pan) {
			// a closed basin's floor, where its water stood and dried: salt
			out.column.biome = Biome::SaltFlat;
		} else if (grown && (lowland || backswamp) && out.column.wet > MARSH_WET && out.column.heat > MARSH_COLD) {
			// standing water in pools between the reeds
			out.column.biome = Biome::Marsh;
			if (fbm(at, m_code.seed_hash + MARSH_POOLS, m_meander * 16, 3, HALF) > ratio(8, 100)) {
				out.water = out.terrain;
				out.setLevel(out.terrain - 1);
				out.kind = Water::Lake;
			}
		} else if (grown && by_river && over_water <= FLOODPLAIN_RISE) {
			// the low ground a big river spreads over in flood, and leaves silt on
			out.column.biome = Biome::Floodplain;
		}
	}

	delta(at, out, true);

	// a bank or a lake's rim raised over the sea's level: dry ground, not sea
	if (out.kind == Water::Sea && out.terrain >= out.water)
		out.kind = Water::None;
	// a dune a river, lake or the sea cut down since is wet sand, not a dune;
	// one a river's banks grew over is held under their ground
	if (out.kind != Water::None || (out.column.biome != Biome::Desert && out.column.biome != Biome::Beach))
		out.dune = 0;
	return out;
}

} // namespace terragen
