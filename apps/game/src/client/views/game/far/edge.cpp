// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/edge.h"
#include "src/client/views/game/far/tiles/coverage.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include <ICameraSceneNode.h>
#include <algorithm>
#include <cmath>

namespace far::edge {

// How far from the eye (blocks) the nearest part of a map block column is
// that the near world doesn't draw, up to `most`: none of the far land is
// nearer. A column it draws is open at every block of it it doesn't have
// (flying, the air round the eye is loaded before the ground under it).
float openFrom(const Coverage &coverage, v3f eye, float most)
{
	const auto &columns = coverage.columns();
	const s32 reach = (s32)std::ceil(most / MAP_BLOCKSIZE) + 1;
	const s32 ex = (s32)std::floor(eye.X / MAP_BLOCKSIZE), ez = (s32)std::floor(eye.Z / MAP_BLOCKSIZE);
	float open = most;
	for (s32 dz = -reach; dz <= reach; dz++)
		for (s32 dx = -reach; dx <= reach; dx++) {
			const v2s16 c((s16)(ex + dx), (s16)(ez + dz));
			// the nearest point of its square (a node's centre is whole: its edge ±½)
			const float x0 = c.X * MAP_BLOCKSIZE - 0.5f, z0 = c.Y * MAP_BLOCKSIZE - 0.5f;
			const float nx = std::clamp(eye.X, x0, x0 + MAP_BLOCKSIZE), nz = std::clamp(eye.Z, z0, z0 + MAP_BLOCKSIZE);
			const float across = std::hypot(eye.X - nx, eye.Z - nz);
			// up or down to the nearest block of it the near world doesn't have
			float up = 0;
			const auto it = columns.find(c);
			if (it != columns.end()) {
				const std::vector<s16> &ys = it->second;
				const auto has = [&](s32 y) { return std::find(ys.begin(), ys.end(), y) != ys.end(); };
				const s32 own = (s32)std::floor((eye.Y + 0.5f) / MAP_BLOCKSIZE);
				if (has(own)) {
					s32 below = own, above = own;
					while (has(below - 1))
						below--;
					while (has(above + 1))
						above++;
					up = std::min(eye.Y - (below * MAP_BLOCKSIZE - 0.5f), (above + 1) * MAP_BLOCKSIZE - 0.5f - eye.Y);
				}
			}
			open = std::min(open, std::hypot(across, up));
		}
	return open;
}

// The share of the way to the nearest far land the near plane may sit at.
// `m_open` is a distance from the eye; the near plane cuts by depth along the
// view, and land at a screen corner is only cos(its angle) as deep: taken as
// half the distance, far land off to the side was clipped, the stand-ins
// behind showing through it as flat slabs as you flew.
float nearShare(const scene::ICameraSceneNode *camera)
{
	const float tan_y = std::tan(camera->getFOV() / 2), tan_x = tan_y * camera->getAspectRatio();
	const float corner = std::atan(std::hypot(tan_x, tan_y)); // the widest angle on screen
	return 0.9f * std::cos(corner);
}

} // namespace far::edge
