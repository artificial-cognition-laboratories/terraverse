// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/land/canopy.h"
#include <algorithm>
#include <cmath>

namespace far::canopy {

namespace {

int32_t floorTo(int32_t v, int32_t size);

} // namespace

Seen of(int32_t ground, float low, float high, float covered, int32_t size, float roll)
{
	Seen out;
	if (covered <= 0)
		return out;
	// the ground's drawn to the nearest voxel's face (the relief's rounding): the first voxel over it is free
	const int32_t free = (int32_t)std::lround((float)(ground + 1) / (float)size) * size;
	// as many voxels as the layer's top stands over that, to the nearest (the land's own rule: a forest a third of a
	// voxel tall is none, two thirds is one)
	const float top = (float)(ground + 1) + high + 1; // its highest leaf's top face
	const int32_t voxels = (int32_t)std::lround((top - (float)free) / (float)size);
	if (voxels < 1) {
		out.shade = std::min(1.f, covered);
		return out;
	}
	if (roll >= covered)
		return out; // (the ground between crowns)
	out.to = free + (voxels - 1) * size;
	out.from = std::clamp(floorTo(ground + 1 + (int32_t)std::floor(low), size), free, out.to);
	return out;
}

float rollOf(const terragen::Atlas::Cell &first)
{
	// (splitmix64 of the block: a cell's first, whatever its level)
	uint64_t h = (uint64_t)(uint32_t)first.region * 0x9e3779b97f4a7c15ull ^ (uint64_t)(uint32_t)first.index * 0xbf58476d1ce4e5b9ull ^
			(uint64_t)first.i * 0x94d049bb133111ebull ^ (uint64_t)first.j * 0xd6e8feb86659fd93ull;
	h ^= h >> 30;
	h *= 0xbf58476d1ce4e5b9ull;
	h ^= h >> 27;
	h *= 0x94d049bb133111ebull;
	h ^= h >> 31;
	return (float)(h >> 40) / (float)(1ull << 24);
}

namespace {

// to the voxel `v` is in: its lowest block
int32_t floorTo(int32_t v, int32_t size)
{
	return (int32_t)std::floor((float)v / (float)size) * size;
}

} // namespace

} // namespace far::canopy
