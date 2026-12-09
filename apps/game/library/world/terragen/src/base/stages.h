// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

/*
	Where a column's read spends its time, stage by stage: the per-place half
	of terragen (land/), which runs millions of times a second, where
	progress.h's Steps time the once-per-world half. Each thread keeps its own
	totals; a stage's time is its own, less the stages it ran inside it
	(exclusive), so the stages add up to the whole.

	Off unless a thread turns it on (the perf tools): then a Timer is one
	branch. Nothing here changes what's made.
*/
namespace terragen::stages {

enum class Stage : uint8_t {
	Ground,       // ground() itself: the rivers' lines, banks, the rest of putting it together
	Column,       // the climate column: the grid's fields where it is
	Terrain,      // terrain(): the surface's pieces put together (craters, mare, flexure, canyons)
	Surface,      // surface(): the land under the grid's cells, before the streams
	Smooth,       // the amplifier's smooth grid surface and its relief
	Landforms,    // the landform catalogue's height
	Detail,       // the detail noise
	Volcanic,     // volcanoes, their plains and calderas
	Dunes,
	Delta,
	Hardness,     // the rock's hardness (cliffs, falls)
	Spot,         // finding a place's grid triangle (Sphere::spot)
	StreamsCarve, // the streams' valleys under a column: each level's branches near, the nearest point of each
	StreamsLattice, // the same at a node of the coarse levels' lattice (streams_coarse.cpp), the first time it's read
	StreamsUnder, // the same under a branch's point as it's grown: the land its bed can't rise over
	StreamsRings, // the runs round a cell, gathered the first time (level 0)
	StreamsIndex, // a region of a level's index, built the first time it's read
	StreamsGrow,  // a branch grown the first time it's asked for (nodes, choices, areas: its walk)
	StreamsKept,  // a region read from what's kept (or looked for and not there)
	Strata,
	Soil,
	Count
};

constexpr const char *NAMES[(int)Stage::Count] = {
	"ground", "column", "terrain", "surface", "smooth", "landforms", "detail", "volcanic", "dunes", "delta", "hardness",
	"spot", "streams carve", "streams lattice", "streams under", "streams rings", "streams index", "streams grow", "streams kept", "strata", "soil",
};

// What's counted without being timed: lookups, to set against the misses (the
// Index and Grow stages' calls) as a cache's hit rate
enum class Count : uint8_t { IndexLookups, HeadLookups, Count };
constexpr const char *COUNT_NAMES[(int)Count::Count] = { "index lookups", "head lookups" };

struct Totals
{
	std::array<uint64_t, (size_t)Stage::Count> ns{};    // exclusive
	std::array<uint64_t, (size_t)Stage::Count> calls{};
	std::array<uint64_t, (size_t)Count::Count> counts{};
};

// This thread's: turned on, its totals from nothing
void start();
// This thread's totals so far, and timing turned off
Totals stop();
bool on();

void count(Count c);

class Timer
{
public:
	explicit Timer(Stage s);
	~Timer();
	Timer(const Timer &) = delete;
	Timer &operator=(const Timer &) = delete;

private:
	bool m_on;
};

} // namespace terragen::stages
