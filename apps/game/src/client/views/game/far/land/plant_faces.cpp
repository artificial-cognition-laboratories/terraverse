// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/land/faces.h"
#include <unordered_set>

namespace far::faces {

void plants(Builder &b, const Tile &tile, const Palette &palette)
{
	const s32 cell = tile.key.cell();
	const auto keyOf = [](s32 i, s32 j, s32 y) { return ((int64_t)(i + 1) * (TILE + 2) + (j + 1)) * (1ll << 32) + (int64_t)(u32)y; };
	std::unordered_set<int64_t> taken;
	for (const PlantVoxel &v : tile.plants)
		taken.insert(keyOf(v.i, v.j, v.y));
	b.plant = true;
	for (const PlantVoxel &v : tile.plants) {
		if (v.i < 0 || v.i >= TILE || v.j < 0 || v.j >= TILE)
			continue; // (the border's: only for its faces' neighbours)
		b.quarter = (u8)((v.i >= TILE / 2) | (v.j >= TILE / 2) << 1);
		const float x0 = (float)(v.i * cell) - 0.5f, x1 = x0 + (float)cell, z0 = (float)(v.j * cell) - 0.5f, z1 = z0 + (float)cell;
		const float y0 = (float)v.y - 0.5f, y1 = y0 + (float)cell;
		const video::SColorf colour = rgb(v.colour);
		if (!taken.count(keyOf(v.i, v.j, v.y + cell)))
			b.flat(x0, x1, z0, z1, y1, UP, colour);
		if (!taken.count(keyOf(v.i, v.j, v.y - cell)))
			b.flat(x0, x1, z0, z1, y0, DOWN, colour);
		static const s32 DI[4] = { 1, -1, 0, 0 }, DJ[4] = { 0, 0, 1, -1 };
		static const Face SIDE[4] = { EAST, WEST, NORTH, SOUTH };
		for (int k = 0; k < 4; k++)
			if (!taken.count(keyOf(v.i + DI[k], v.j + DJ[k], v.y)))
				b.side(x0, x1, z0, z1, y0, y1, SIDE[k], colour);
	}
	b.plant = false;
}


} // namespace far::faces
