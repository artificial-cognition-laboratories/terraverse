// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/terra/terragen/src/spec/code.h"
#include <cstdint>

/*
	How big a world's things are in blocks: its radius, a grid cell, a metre,
	a unit of elevation. Each a function of the code alone, so the grid and
	the land read the same numbers without a World.
*/
namespace terragen {

/*
	Heights in metres (planning/sprint-93-scale.md). A unit of the grid's
	elevation is 5 km (the lapse rate's: 0.9 of heat, ~33 °C, is Earth's
	6.5 °C/km over 5 km). A body is blocks per metre √(R / R⊕) (R in blocks,
	R⊕ Earth's radius in metres; at most 1): an Earth-sized world is a block
	a metre, and a smaller one's mountains are steeper than real by 1/that
	(proportional heights would leave small worlds flat, real ones make
	needles).
*/
constexpr int32_t METRES_PER_UNIT = 5000;
constexpr int64_t EARTH_RADIUS_M = 6371000;

// Blocks from the centre to the surface (fixed), as the code's size round the equator
int64_t radiusOf(const WorldCode &code);
// A grid cell's spacing, in blocks (fixed)
int64_t cellBlocksOf(const WorldCode &code);
// A distance on the unit sphere (fixed), in blocks on a body of this radius (fixed)
inline int64_t blocksOf(fix unit, int64_t radius) { return ((int64_t)unit * radius) >> FRAC; }
fix blocksPerMetre(const WorldCode &code);
// Blocks per unit of elevation, land and sea alike.
inline fix heightScale(const WorldCode &code) { return mul(blocksPerMetre(code), toFix(METRES_PER_UNIT)); }

} // namespace terragen
