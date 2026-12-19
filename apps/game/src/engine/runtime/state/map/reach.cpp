// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/state/map/reach.h"
#include "src/engine/platform/base/constants.h"
#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace {

constexpr float STEP = MAP_BLOCKSIZE / 2.0f; // nodes between samples of the way
constexpr float MOVING = 4;                  // nodes a second: slower than this, the shells do it

v3s16 blockOf(v3f p);

} // namespace

Reach::Reach(Opts opts) : o(opts) {}

std::vector<Reach::Block> Reach::along(v3f at, v3f velocity) const
{
	std::vector<Block> out;
	const float speed = velocity.getLength();
	if (speed < MOVING)
		return out;
	const v3f way = velocity / speed;
	// across: level and square to the way (a way straight up or down has none)
	v3f side(-way.Z, 0, way.X);
	if (side.getLengthSQ() > 1e-6f)
		side.normalize();
	const float length = std::min(o.most, speed * o.seconds);
	std::unordered_set<v3s16> seen;
	for (float s = 0; s <= length; s += STEP) {
		const v3f p = at + way * s;
		for (int k = 0; k <= o.across; k++)
			for (int sign : { 1, -1 }) {
				if (k == 0 && sign < 0)
					continue;
				const v3s16 middle = blockOf(p + side * (float)(sign * k * MAP_BLOCKSIZE));
				for (int dy = -o.below; dy <= o.above; dy++) {
					const v3s16 b = middle + v3s16(0, dy, 0);
					if (seen.insert(b).second)
						out.push_back({ b, s / speed });
				}
			}
	}
	return out;
}

namespace {

v3s16 blockOf(v3f p)
{
	return v3s16(std::floor(p.X / MAP_BLOCKSIZE), std::floor(p.Y / MAP_BLOCKSIZE), std::floor(p.Z / MAP_BLOCKSIZE));
}

} // namespace
