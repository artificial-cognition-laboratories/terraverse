// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/make/place/terra_tree.h"

#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/runtime/state/map/map.h"

namespace terra::tree {

namespace {
constexpr s16 SHORTEST = 4, TALLEST = 6; // its trunk, blocks
// a roll from its seed: the same on every machine
u32 roll(u32 seed, u32 salt);
}

Blocks blocks(const NodeDefManager *ndef)
{
	const auto need = [&](const char *name) {
		content_t c;
		if (!ndef->getId(name, c))
			throw BaseException(std::string("terra: the game has no ") + name + " (trees are made of it)");
		return c;
	};
	return { need("core:log"), need("core:leaves") };
}

void grow(MMVManip &vm, v3s16 at, u32 seed, v3s16 lo, v3s16 hi, const Blocks &blocks)
{
	const auto inside = [&](v3s16 p) {
		return p.X >= lo.X && p.X <= hi.X && p.Y >= lo.Y && p.Y <= hi.Y && p.Z >= lo.Z && p.Z <= hi.Z;
	};
	const s16 tall = SHORTEST + (s16)(roll(seed, 1) % (TALLEST - SHORTEST + 1));
	// its crown: two wide layers round the trunk's top, then two narrower over it; corners left out at random
	for (s16 dy = tall - 2; dy <= tall + 1; dy++) {
		const s16 r = dy < tall ? REACH : 1;
		for (s16 dz = -r; dz <= r; dz++)
			for (s16 dx = -r; dx <= r; dx++) {
				const v3s16 p = at + v3s16(dx, dy, dz);
				const bool corner = std::abs(dx) == r && std::abs(dz) == r;
				if (!inside(p) || (corner && roll(seed, (u32)(dx * 31 + dz * 17 + dy * 7 + 100)) % 2))
					continue;
				if (vm.getNodeNoExNoEmerge(p).getContent() == CONTENT_AIR)
					vm.setNodeNoEmerge(p, MapNode(blocks.leaves));
			}
	}
	for (s16 dy = 0; dy < tall; dy++) {
		const v3s16 p = at + v3s16(0, dy, 0);
		if (!inside(p))
			continue;
		const content_t c = vm.getNodeNoExNoEmerge(p).getContent();
		if (c == CONTENT_AIR || c == blocks.leaves)
			vm.setNodeNoEmerge(p, MapNode(blocks.log));
	}
}

namespace {
u32 roll(u32 seed, u32 salt)
{
	u32 h = seed ^ (salt * 0x9E3779B1u);
	h ^= h >> 15;
	h *= 0x2C1B3C6Du;
	h ^= h >> 12;
	h *= 0x297A2D39u;
	h ^= h >> 15;
	return h;
}
} // namespace

} // namespace terra::tree
