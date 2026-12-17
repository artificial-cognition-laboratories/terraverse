// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <functional>

#include "library/universe/worlds/gen/terra/terragen/src/spec/code.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/surface/craters.h"
#include "library/platform/fixed/fixed.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/shape/geology.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/grid/setting.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/surface/lid.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/sphere.h"
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace terragen {

/*
	The whole world at coarse resolution, with its water worked out: where
	every cell drains, how much rain passes through it, where it pools into
	lakes, and how far running water has worn the land down. Built once per
	world code (see gridFor) and shared. Cells are gridSphere()'s.
*/
struct Grid
{
	fix sea_offset;                // subtracted from the history's heights: the Land share is exact
	std::vector<fix> base;         // elevation after the sea offset, before erosion
	std::vector<fix> eroded;       // after erosion
	// what erosion changed on the land (eroded − base; 0 under the sea, where
	// a column keeps the floor as made): read between cells, so a coast
	// beside a shelf filled deep doesn't step
	std::vector<fix> worn;
	// what rivers laid down on each cell (elevation, so 1/160 is a block on
	// land): floodplains, fans, filled lakes, the shelf off a river's mouth
	std::vector<fix> sediment;
	std::vector<fix> placer;       // how rich what was laid here is in heavy grains (0..1): placer gold and tin
	int64_t to_deep = 0;           // what rivers carried past the shelf (elevation × fixed area)
	int64_t uplifted = 0;          // what the plates pushed up meanwhile (the same units)
	int64_t hollows = 0;           // what fills hollows too small to be lakes (the same units; not carried)
	std::vector<fix> filled;       // the water surface: = eroded on dry land, above it on lakes
	std::vector<int32_t> receiver; // the cell this one drains into; −1 = the sea (or a polar wall)
	std::vector<int64_t> drained;  // rain-weighted area draining through, in fixed cell units
	// …of it what runs as water: less the snow that never melts (an ice
	// sheet's, which flows away as ice). Rivers are drawn by it; the land's
	// valleys, which the ice ages' glaciers cut as well, by `drained`
	std::vector<int64_t> runoff;
	// …and of that what's left once the land's given its share back to the
	// air (Turc–Pike: runoff()), so a dry basin's river is a thin one: what
	// a river carries, and what its width is by (fixed cell units)
	std::vector<int64_t> discharge;
	std::vector<uint8_t> lake;     // 1 where water pools at least a block deep
	std::vector<uint8_t> pan;      // 1 on a closed basin's dry floor: salt, where its water dried
	// On lake cells, the lake's one surface: its outlet, the lowest filled
	// level in the basin. (The fill's jitter leaves the rest a hair higher,
	// which in blocks would be steps that spill across the lake.)
	std::vector<fix> lake_level; // (a pan's too: where its water stood)
	// the climate (climate.h), per cell: rain relative to the land's median in
	// each season ([0] the north's summer, [1] the south's), and how fertile
	// the ground is (0..1: what rock and rivers supply, less what rain washes out)
	std::vector<fix> rain_season[2];
	std::vector<fix> sea_heat; // what the ocean currents add to the heat (negative: cold water), coasts included
	// the year's mean surface wind, in the planet's frame (climate.h); and on
	// a coast's cells how hard the waves come in (0..1: the open sea upwind of
	// it, sheltered bays and lee shores least; 0 off the coast; sprint 112)
	std::vector<fix> wind[3];
	std::vector<fix> surf;
	// the yearly mean heat at sea level (currents in it), and what it gains per
	// unit of sunlight above the year's (the seasons; climate.h)
	std::vector<fix> heat, heat_gain;
	fix ice = 0; // the share of the planet frozen over
	std::vector<fix> fertility;
	int64_t river_threshold;       // drained area that makes a river (fixed mean-cell units)
	int64_t stream_threshold;      // …and a stream: four times as much of the land carries one

	// geology (geology.h): the plates under it, each cell's province, the
	// volcanoes, and which volcanoes' slopes reach each cell
	// (volcano_list[volcano_start[i] .. volcano_start[i + 1]])
	Tectonics tectonics;
	std::vector<History::Event> history; // what happened to the plates (history.cpp), oldest first
	std::vector<Setting> setting;   // what its history made each cell (setting.h)
	std::vector<Province> province;
	std::vector<Volcano> volcanoes;
	// a lid's rise and the canyons split from it (lid.h); no rise: at (0, 0, 0)
	Dir rise{ 0, 0, 0 };
	std::vector<Canyon> canyons;
	std::vector<uint32_t> volcano_start;
	std::vector<uint16_t> volcano_list;
	// impacts (craters.h): craters wider than two cells, stamped into `base`
	// (crater_stamp, elevation) and indexed per cell like the volcanoes; a
	// column reads them exactly instead, and classes from crater_from itself
	std::vector<Crater> craters;
	std::vector<fix> crater_stamp, crater_young; // the old ones' (under the lava), the young's
	std::vector<uint32_t> crater_start, crater_list;
	int crater_from = 0;
	// maria (planning/sprint-95-maria.md): lava that welled up through thin
	// crust into the basins and spread, level. Per cell: how deep it lies
	// (0: none), its surface (where none, the ground before it), its
	// titanium (0..1, each pool its own), and how thin the crust is (0..1)
	std::vector<fix> mare, mare_level, titanium, thin;

	fix rain(int32_t i) const { return (rain_season[0][i] + rain_season[1][i]) / 2; }
	bool river(int32_t i) const { return base[i] >= 0 && runoff[i] >= river_threshold; }
	bool stream(int32_t i) const { return base[i] >= 0 && runoff[i] >= stream_threshold; } // rivers included
	int32_t size() const { return (int32_t)base.size(); }
};

// The grid for a world code, built on first use and shared after (thread-safe).
std::shared_ptr<const Grid> gridFor(const WorldCode &code);
// A grid built afresh, told of the land before erosion and after each of its rounds (the wiki's time-lapse).
// Watching changes nothing it makes. `area`: rain gathered through each cell.
struct ErosionRound
{
	const std::vector<fix> &land, &sediment;
	const std::vector<int64_t> &area;
};
std::shared_ptr<const Grid> watchErosion(const WorldCode &code, const std::function<void(const ErosionRound &)> &watch);
// The land as each stage of the grid's making leaves it (the terragen lab's scrubber, sprint 180): each cell's
// height (units of elevation, the sea at 0) after the plates, the coasts, the ice's scour, each round of the
// erosion, and the water's surface; built afresh. Watching changes nothing it makes.
struct GridStage
{
	std::string name;
	std::vector<fix> height;
};
std::vector<GridStage> gridStages(const WorldCode &code);
// Keep built grids in `dir` as well, so a world opened before needn't be
// worked out again. `build` names the world model (TERRAGEN_SOURCES): only its
// own river levels and atlas layouts are read (a code means the same world,
// but changed sources may not reach it the same way), the others are removed. Grids go by `grid_build` instead, what they're
// built from (GRID_SOURCES), so changing how a column's read keeps them. Not
// called: nothing is kept (tools, tests of terragen alone).
// What's kept: grids (and the atlas's extents, the river levels) alone, or the land a code decides too (loadKept:
// its river regions; the game's, sprint 151). terragen's own tests keep grids alone, so they build the land they test.
enum class Keep { Grids, Land };
void keepGridsIn(const std::string &dir, const std::string &build, const std::string &grid_build, Keep keep = Keep::Grids);
// The hash of the sources grids are built from (generated: terragen/CMakeLists.txt)
extern const char GRID_SOURCES[];
// The hash of all terragen's sources (generated: terragen/CMakeLists.txt)
extern const char TERRAGEN_SOURCES[];
// An atlas's regions' extents (Atlas::Atlas: thousands of the projection's
// probes a region), kept beside the grids by its code; none if not kept
std::optional<std::vector<int64_t>> loadAtlasExtents(const std::string &code);
void saveAtlasExtents(const std::string &code, const std::vector<int64_t> &extents);
// What a world's code decides, made once and kept by name beside its grid (a river region: sprint 151), by the
// whole build as the atlas's are; none if it isn't kept, or nothing is. Any thread, no lock held while reading
// or writing. Kept for good: what a code decides never changes.
std::optional<std::string> loadKept(const std::string &code, const std::string &name);
void saveKept(const std::string &code, const std::string &name, const std::string &bytes);
bool keptExists(const std::string &code, const std::string &name);

// Every cell, lowest first (level with level: lower index first).
std::vector<int32_t> lowestFirst(const std::vector<fix> &height);

// The landmass field: where land is, before the sea is placed.
fix landmass(const WorldCode &code, const Dir &d);

// Where a range is pushed up harder than this (Grid::tectonics.belt), its
// core holds the veins that rivers wear placers from (and none lie there).
constexpr fix VEIN_CORE = ratio(1, 2);

// How much of a column's ground is what rivers laid down (0..1): a
// sediment thickness (Grid::sediment), full at ten blocks.
inline fix alluvium(fix sediment) { return clamp(sediment * 16, 0, ONE); }

// Distinct noise streams, so the fields are independent.
enum Stream : uint32_t { CONTINENT = 0, COAST = 3, RIDGE = 7, HEAT = 13, DETAIL = 41, SOIL_NOISE = 53, BLEND = 59, MEANDER = 71, SHORE = 79, SCOURED = 83, GULLIES = 89, RIFTS = 419, ALPINE = 431, RIVER_BEDS = 467, PROVINCE_EDGES = 491, BRAIDS = 503, DUNES = 509, RAVINES = 521, CRAGS = 523, LAVA_PLAINS = 541, KARST = 547, RIVER_REACHES = 557 }; // (479 was the rivers' wander, 97 the basins')

} // namespace terragen
