// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/forest/forest.h"
#include "src/server/world/generate/land/terra_column.h"
#include <optional>

/*
	The grass on a column (sprint 170): the ground's own stand, under whatever
	else grows there. A pure function of the column, its cover and the forest,
	as terra::standing is, so the generator, the client's maker and the far
	view agree. Grass wants light, so it's thickest in the open and thin under
	a closed wood; it's chosen among the sward's lineages by how well each does
	here (flora::Forest::choose), so dry valleys grow spike grasses, wet banks
	reeds, cool moist ground panicle grasses.
*/
namespace terra {

struct Grass
{
	uint32_t id;       // flora::Forest::idOf: its lineage, rounded site and individual
	int lineage;
	uint8_t height;    // sixteenths, the ground to its heads' tops
	uint8_t density;   // of the most a node holds, /255
};

// The grass on a column at (x, z) on its land, if any (none under water or lava: the caller's to know)
std::optional<Grass> sward(const flora::Forest &forest, const terra::Column &c, const terragen::Cover &cover, int32_t x, int32_t z);

} // namespace terra
