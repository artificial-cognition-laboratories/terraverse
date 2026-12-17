// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/genes/genes.h"

/*
	Where a plant stands, and what that makes of its lineage:

	- a Site is what terragen knows of a column: its climate, its soil, its
	  slope and wind;
	- a Strategy is what the site comes to: how far warmth, water and food
	  are met (vigour), and how often the ground or the weather knocks a plant
	  back (disturbance). Ecology's triangle: competitors where both are kind,
	  tolerators where supply is short, pioneers where the ground is new;
	- Traits are a lineage's answer to a site, all moved by the strategy
	  together, so the same conditions give the same look everywhere.
*/
namespace flora {

using terragen::HALF;

struct Site
{
	// a column's climate, in terragen's units (Column)
	fix heat = 0;   // ~−1 frozen .. 1 scorching
	fix wet = 0;    // ~−1 arid .. 1 soaked
	fix season = 0; // when the rain falls: 1 all in summer .. −1 all in winter
	// its soil (Soil, Cover)
	fix fertility = HALF;
	fix sand = ratio(4, 10), clay = ratio(2, 10); // shares of the fine earth
	fix stones = 0;
	int32_t depth = 4; // blocks of soil over the rock
	// what knocks a plant back
	fix wind = 0;  // 0 calm .. 1 a gale most days
	fix slope = 0; // rise over run
	fix upset = 0; // 0..1: how lately the ground was made or moved (fresh lava, a dune, a river's bar)
	bool bank = false; // beside a river or lake: water whatever the rain
	fix light = ONE;   // 0..1 of the open sky's, under whatever stands over it
};

enum class Kind : uint8_t { Competitor, Tolerator, Pioneer, Count };
extern const char *const KIND_NAMES[(int)Kind::Count];

// What holds a plant back most.
enum class Limit : uint8_t { None, Cold, Drought, Hunger, Rooting, Shade, Wet, Count };
extern const char *const LIMIT_NAMES[(int)Limit::Count];

struct Strategy
{
	fix warmth, water, light, food, rooting; // 0..1 each: how far the site meets that need
	fix vigour;      // what can grow there: the climate's shorter supply, scaled by the ground's
	fix disturbance; // 0..1
	Kind kind;
	Limit limit;
};
Strategy strategy(const Site &site);

// One plant's place in its own life and in the year.
struct Life
{
	fix age = ratio(60, 100); // 0 a seedling .. 1 as old as its kind gets
	fix season = HALF;        // 0 midwinter, a quarter spring, a half midsummer, three quarters autumn
};

struct Traits
{
	bool lives;  // (not: `why` says what it can't bear)
	Limit why;
	Genome genes; // its lineage's, as the site and its life bent them: Height is its own now
	Cover cover;
	int32_t grain;  // its voxels to a block's side (2, 4 or 16)
	bool evergreen;
	fix leafing;    // 0 bare .. 1 in full leaf
	fix flowering;  // 0..1 of its bloom, now
	fix lean;       // how far the wind bends it, 0..1
	fix slope;      // the ground it stands on, rise over run (its stem sets off square to it, downhill along +x)
	fix age;
	fix patch;      // a cover's radius on the ground, blocks
	Colours colours; // its leaves' as the site and season shade them
	fix gene(Gene g) const { return genes[(int)g]; }
};
Traits traits(const Lineage &lineage, const Site &site, const Life &life = Life());

} // namespace flora
