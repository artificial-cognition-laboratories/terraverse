// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/forest/forest.h"
#include "src/server/world/generate/land/terra_column.h"
#include <optional>
#include <vector>

/*
	What stands on a column: the one decision every reader of the world's
	plants makes alike (the generator placing them, the far view's canopy,
	later a harvest finding what it cut). A pure function of the column,
	its cover and the forest, so they never drift apart.
*/
namespace terra {

// A column's place as flora knows it: its climate, its soil, its cover. `under`: a small plant's, under what
// canopy the cover makes (its light what the canopy leaves); else a tree's, in the open.
// The site a plant of that layer grows in: its light what the layers over it leave
flora::Site siteOf(const terra::Column &c, const terragen::Cover &cover, flora::Forest::Layer layer);

struct Standing
{
	uint32_t id;  // flora::Forest::idOf: its lineage, rounded site and individual
	int lineage;
	flora::Forest::Layer layer;
	bool tree;    // at one of terragen's tree spots: its wood blocks, its crown drawn
	int turn;     // quarter turns
	bool mirror;
	bool sloped;  // its ground's steep enough that it grows set off downhill (+x): it's turned to face down the slope
};

// Of the columns between trees, the share that grow a plant where the cover's closed (the rest, as it thins).
constexpr terragen::fix GROUND_PLANTS = 60 * terragen::ONE / 100;

// Ground this steep (rise over run) or more is a slope a plant grows off (flora::Forest::idOf rounds it so).
constexpr terragen::fix SLOPED = terragen::ONE / 8;

// The plant on a column at (x, z) on its land, if any: a tree at terragen's tree spots; between them, as thick
// as the cover, one that grows under.
std::optional<Standing> standing(const flora::Forest &forest, const terra::Column &c, const terragen::Cover &cover, int32_t x, int32_t z);

/*
	What stands over many columns as one, seen from afar (a far cell): of the plants `standing` puts there, the
	lineages and how much of them each is. Its trees' (at tree spots) apart from what grows between them. `spacing`:
	the blocks between the places it's read at: a layer's clumps show where they're no finer (flora::Forest::mix).
*/
struct Growing
{
	struct Kind
	{
		uint32_t id; // its plant, as at a spot of these (its rounded site's)
		int lineage;
		float share; // of the layers' plants
	};
	std::vector<Kind> under, trees;
};
Growing growing(const flora::Forest &forest, const terra::Column &c, const terragen::Cover &cover, int32_t x, int32_t z, int32_t spacing);

// The tree a forest has at (x, z) in the open, tree spot or not (the far view's canopy, a stand's look from afar).
std::optional<Standing> treeAt(const flora::Forest &forest, const terra::Column &c, const terragen::Cover &cover, int32_t x, int32_t z);

} // namespace terra
