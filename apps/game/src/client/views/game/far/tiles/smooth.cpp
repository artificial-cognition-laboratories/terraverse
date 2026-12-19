// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/tiles/smooth.h"
#include "src/client/views/game/far/land/terrain.h"
#include "src/engine/platform/base/exceptions.h"
#include <algorithm>
#include <cmath>

namespace far::smooth {

std::vector<float> texels(const std::vector<float> &heights, const std::vector<float> &corners)
{
	constexpr int N = TILE + 1;
	if (heights.size() != (size_t)N * N || corners.size() != (size_t)N * N * 6)
		throw BaseException("far: a smooth tile's corners need its heights and places (Relief::smooth, Tiling::corners)");
	const auto up = [&](int i, int j) {
		const size_t c = ((size_t)j * N + i) * 6;
		return v3f(corners[c + 3], corners[c + 4], corners[c + 5]);
	};
	const auto place = [&](int i, int j) {
		i = std::clamp(i, 0, TILE);
		j = std::clamp(j, 0, TILE);
		const size_t k = (size_t)j * N + i, c = k * 6;
		return v3f(corners[c], corners[c + 1], corners[c + 2]) + up(i, j) * heights[k];
	};
	std::vector<float> out((size_t)N * N * 8);
	for (int j = 0; j < N; j++)
		for (int i = 0; i < N; i++) {
			const size_t k = (size_t)j * N + i;
			v3f way_up = up(i, j);
			way_up.normalize();
			v3f normal = (place(i, j + 1) - place(i, j - 1)).crossProduct(place(i + 1, j) - place(i - 1, j));
			if (normal.dotProduct(way_up) < 0)
				normal = -normal;
			normal.normalize();
			float *t = &out[k * 8];
			t[0] = heights[k];
			t[1] = normal.X;
			t[2] = normal.Y;
			t[3] = normal.Z;
			// each way: the land's highest over its level (for the star), and over its own slope (for the sky)
			const v3f here = place(i, j);
			u32 bytes[8];
			float open = 0;
			for (int w = 0; w < 8; w++) {
				float level = 0, slope = 0; // sines
				for (int s = 1; s <= REACH; s++) {
					const int a = i + HORIZON_WAYS[w][0] * s, b = j + HORIZON_WAYS[w][1] * s;
					if (a < 0 || b < 0 || a > TILE || b > TILE)
						break;
					v3f to = place(a, b) - here;
					const float far = to.getLength();
					if (far <= 0)
						continue;
					level = std::max(level, to.dotProduct(way_up) / far);
					slope = std::max(slope, to.dotProduct(normal) / far);
				}
				bytes[w] = (u32)std::lround(std::asin(std::clamp(level, 0.f, 1.f)) / (float)(M_PI / 2) * 255.f);
				open += 1 - slope; // (the sky a way, as much as the land round it leaves over its slope)
			}
			t[4] = (float)(bytes[0] | bytes[1] << 8 | bytes[2] << 16);
			t[5] = (float)(bytes[3] | bytes[4] << 8 | bytes[5] << 16);
			t[6] = (float)(bytes[6] | bytes[7] << 8);
			t[7] = open / 8;
		}
	return out;
}

} // namespace far::smooth
