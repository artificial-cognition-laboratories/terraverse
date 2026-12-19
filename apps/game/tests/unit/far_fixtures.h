// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/land/terrain.h"
#include "src/engine/build/define/species/species.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include <cmath>

// What the far view's tests share: a small planet, and a horizon with made-up block ids (the far view only compares them)
namespace far::fixtures {

// An atlas planet as Terraverse's worlds are, 8 192 blocks round: its far view tiles its regions
inline const terragen::Atlas::Params ATLAS = terragen::Atlas::standard(8192 / (2 * M_PI));

inline Horizon horizon()
{
	Horizon h;
	h.code = "TF28.dGVycmE";
	h.water_level = 1;
	h.species = species::preview();
	terra::Blocks &b = h.content.blocks;
	content_t next = 100;
	for (terra::BiomeBlocks &bb : b.biomes)
		bb = { next++, next++, next++, 11, 1, 3, 1, 0 };
	b.stone = 10;
	b.water = 11;
	b.lava = 13;
	b.placer = 14;
	b.soil = 15;
	for (auto &kinds : b.soils)
		for (content_t &c : kinds)
			c = next++;
	for (content_t &c : b.rock)
		c = next++;
	b.ore[0] = CONTENT_IGNORE;
	for (size_t i = 1; i < std::size(b.ore); i++)
		b.ore[i] = next++;
	h.content.leaf = next++;
	return h;
}

} // namespace far::fixtures
