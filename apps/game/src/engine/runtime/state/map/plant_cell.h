// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/base/constants.h"
#include <algorithm>
#include <cmath>
#include <optional>

/*
	The cells what grows on the ground stands in (2026-12-22): a node's top is a 4 × 4 grid, and each plant takes a
	cell a quarter, a half or a whole block across, on that size's grid. A plant block (drawn plantlike, group plant)
	is drawn in its cell, as wide as it and as tall (its picture's square), its visual_scale saying which size; it's
	pointed at there too. Pure: the same on every thread and on server and client alike.
*/
namespace plant_cell {

constexpr float SIZES[] = { 0.25f, 0.5f, 1.f }; // blocks across: the game's sizes

// A cell: its corner in its node (0..1 each way, x and z) and how far across it is
struct Cell
{
	float u = 0, v = 0, size = 1;
	bool overlaps(const Cell &o) const
	{
		return u < o.u + o.size && o.u < u + size && v < o.v + o.size && o.v < v + size;
	}
};

// Of SIZES, the nearest
inline float nearest(float size)
{
	float best = SIZES[0];
	for (const float s : SIZES)
		if (std::abs(s - size) < std::abs(best - size))
			best = s;
	return best;
}

// The cell a plant of `size` stands in at its foot: one of its size's grid, by a roll of where it is
inline Cell of(v3s16 foot, float size)
{
	u32 h = (u32)foot.X * 0x8da6b343u ^ (u32)foot.Y * 0xd8163841u ^ (u32)foot.Z * 0xcb1ab31fu;
	h = (h ^ (h >> 16)) * 0x7feb352du;
	h ^= h >> 15;
	const int across = std::max(1, (int)std::lround(1 / size));
	const int i = (int)(h % (u32)(across * across));
	return Cell{ (i % across) * size, (i / across) * size, size };
}

// A plant block's cell, where it's one (drawn plantlike, in group plant)
inline std::optional<Cell> ofBlock(const ContentFeatures &f, v3s16 p)
{
	if (f.drawtype != NDT_PLANTLIKE || itemgroup_get(f.groups, "plant") <= 0)
		return std::nullopt;
	return of(p, nearest(f.visual_scale));
}

// Its box as it's drawn and pointed at: its cell, as tall as it's across (BS, round its node's centre)
inline aabb3f box(const Cell &c)
{
	return aabb3f(v3f(c.u - 0.5f, -0.5f, c.v - 0.5f) * BS, v3f(c.u + c.size - 0.5f, c.size - 0.5f, c.v + c.size - 0.5f) * BS);
}

} // namespace plant_cell
