// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/world/terragen/src/world.h"
#include "library/world/terragen/src/base/noise.h"
#include "library/world/terragen/src/base/stages.h"
#include "library/world/terragen/src/land/rivers/river_line.h"

/*
	What land/'s stages share, and nothing outside land/ includes: the noise
	streams' seeds, the tuning each stage reads, and how coarsely this thread
	reads (World::Coarse). (Out of world.cpp as it was; each constant moves
	to the one stage that reads it as the stages become leaves of their own.)
*/
namespace terragen {


enum MareStream : uint32_t { WRINKLE = 239, RILLE = 241, DOME = 251, RAY = 257, LINEA = 263, CHAOS = 293, CAP = 307, FLOW = 311, CANYON = 313, PATERA = 317, FOLDS = 367 };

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

inline Place turned(const Place &p)
{
	auto row = [&](int k) { return (int32_t)((TURN[k][0] * p.x + TURN[k][1] * p.y + TURN[k][2] * p.z) >> 30); };
	return Place(row(0), row(1), row(2));
}

// The detail's noise, −1..1: rolling (fbm) and ridged (each octave folded at
// its middle: sharp crests, V-shaped valleys), mixed `ridges` of the way
inline fix detailNoise(Place d, uint32_t seed, int32_t frequency, int octaves, fix ridges)
{
	const stages::Timer timer(stages::Stage::Detail);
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

inline Biome classify(fix e, fix heat, fix wet, fix season)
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
extern thread_local int64_t t_least;
// whether this thread's coarse rivers are widened to show on every cell (World::Coarse)
extern thread_local bool t_widened;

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

inline fix coneProfile(VolcanoKind kind, fix t)
{
	switch (kind) {
	case VolcanoKind::Arc: return mul(t, t);
	case VolcanoKind::Hotspot: case VolcanoKind::Giant: { const fix x = ONE - t; return ONE - mul(x, x); }
	default: return mul(t, sqrt(t));
	}
}


// The daily swing either side of the day's mean, in °C: 6 where the air is
// average, 3 where soaked, 9 where arid; half that over water.
inline fix dailySwing(const Column &c)
{
	fix swing = toFix(6) - c.wet * 3;
	return c.elevation < 0 ? swing / 2 : swing;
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

// How much smoother a shield's bumps are than a young plain's (Tectonics::stable)
static const fix SHIELD_SMOOTH = ratio(60, 100);

// how far over and under the sea a coast is worn (blocks), and by how much at most;
static const int32_t COAST_REACH = 40, COAST_RELIEF = 20;
// how far a coast's height is read off, in cells, on the hardest rock
static const fix COAST_WARP = ratio(70, 100);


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
inline bool grows(Biome b)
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
inline int64_t riverLoop(int64_t width) { return RiverLine::LOOP * std::max<int64_t>(width, toFix(4)); }
// A braided river (sprint 112): its width river_kind.h's; its bars, gravel islands at its water's level, stand where noise of about
// BRAID_BAR of its widths' wavelength along it (BRAID_LONG times shorter
// across) is over BRAID_DRY (of its swing, ±1), none within a block of its edges
static const fix BRAID_BAR = ratio(12, 10), BRAID_DRY = ratio(10, 100);
static const int32_t BRAID_LONG = 4;
// and never wider than a cell over this: wider, a run between two centres is
// a slab with straight banks, its ends not meeting the next run's
static const int64_t WIDEST = 6;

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

} // namespace terragen
