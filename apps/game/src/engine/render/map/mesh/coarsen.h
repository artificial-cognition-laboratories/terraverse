// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/sim/ground/ground.h"
#include <algorithm>

namespace detail {

// A node's smoothed ground at a block's detail g (sixteenths a voxel): each g² of columns at their mean height, to the
// nearest g sixteenths, its surface there if any of the fine one's is. The mesher's (drawGround) and the heights'
// (march::Builder) alike, so a block looks the same drawn either way.
inline ground::Top coarsen(const ground::Top &t, int g)
{
	using ground::STEPS;
	ground::Top out = t;
	for (int x = 0; x < STEPS; x += g)
		for (int z = 0; z < STEPS; z += g) {
			int sum = 0;
			bool surface = false;
			for (int a = 0; a < g; a++)
				for (int b = 0; b < g; b++) {
					sum += t.cells[x + a][z + b];
					surface |= t.surface[x + a][z + b];
				}
			const int h = std::clamp((sum + g * g * g / 2) / (g * g * g) * g, 0, 2 * STEPS);
			for (int a = 0; a < g; a++)
				for (int b = 0; b < g; b++) {
					out.cells[x + a][z + b] = u8(h);
					out.surface[x + a][z + b] = surface;
				}
		}
	return out;
}

// Each of a node's levels of detail at once, the finest first: visit(k, i, j, h) for each column of level k (2^k
// sixteenths a voxel, i and j counted in them) with a surface, at height h. Each level's made from the one finer by
// its cells' exact sums: what coarsen(t, 2^k) gives at that column, without a copy a level.
template <typename Visit>
void eachLevel(const ground::Top &t, int levels, Visit visit)
{
	using ground::STEPS;
	int sum[STEPS][STEPS];
	bool surface[STEPS][STEPS];
	for (int i = 0; i < STEPS; i++)
		for (int j = 0; j < STEPS; j++) {
			sum[i][j] = t.cells[i][j];
			surface[i][j] = t.surface[i][j];
		}
	for (int k = 0; k < levels; k++) {
		const int g = 1 << k, per = STEPS / g;
		if (k > 0) // (in place: each read is at or past what's been written)
			for (int i = 0; i < per; i++)
				for (int j = 0; j < per; j++) {
					const int a = 2 * i, b = 2 * j;
					sum[i][j] = sum[a][b] + sum[a + 1][b] + sum[a][b + 1] + sum[a + 1][b + 1];
					surface[i][j] = surface[a][b] || surface[a + 1][b] || surface[a][b + 1] || surface[a + 1][b + 1];
				}
		for (int j = 0; j < per; j++)
			for (int i = 0; i < per; i++)
				if (surface[i][j])
					visit(k, i, j, k == 0 ? sum[i][j] : std::clamp((sum[i][j] + g * g * g / 2) / (g * g * g) * g, 0, 2 * STEPS));
	}
}

} // namespace detail
