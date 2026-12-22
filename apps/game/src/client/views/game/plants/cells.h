// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include "library/universe/worlds/sim/flora/sprig/sprig.h"
#include "src/engine/runtime/state/map/plant_cell.h"
#include <algorithm>
#include <cmath>

/*
	The cells what grows on the ground stands in (2026-12-22): a node's top is a 4 × 4 grid, and each plant takes a
	cell a quarter, a half or a whole block across, on that size's grid, so none overlaps the next. A small plant
	takes the cell of its own size (by its natural width; its footprint exactly the cell, its height whole quarters); the grass (sward::Lay) fills
	what's left round it. Pure: a plant's place and size, the same on every thread that asks.
*/
namespace plants::cells {

using plant_cell::SIZES;
using plant_cell::Cell;
using plant_cell::nearest;
using plant_cell::of;

constexpr float STEP = 0.25f; // blocks: what a plant's height is a whole number of

// A height (blocks) as it's drawn: the nearest whole number of STEPs, one at least
inline float tall(float height)
{
	return std::max(1.f, std::round(height / STEP)) * STEP;
}

/*
	A grass's tuft is made for its box (flora::tuft::Box): which of SIZES across and how many STEPs tall. The meshes
	are a grass's, so the box rides in the id a tuft asks the catalogue for (and the grass's draw keys its meshes by),
	over the grass's own: its size's index in two bits, its STEPs in six.
*/
constexpr u32 TUFT_ID_BITS = 24;
struct TuftKey
{
	u32 id;              // the grass's own
	float across, height; // blocks
};
inline u32 tuftId(u32 id, float across, float height)
{
	int size = 0;
	for (int i = 0; i < 3; i++)
		if (std::abs(SIZES[i] - across) < 1e-3f)
			size = i;
	const u32 steps = (u32)std::clamp((int)std::lround(height / STEP), 1, 63);
	return (id & ((1u << TUFT_ID_BITS) - 1)) | (u32)size << TUFT_ID_BITS | steps << (TUFT_ID_BITS + 2);
}
inline TuftKey tuftOf(u32 key)
{
	return TuftKey{ key & ((1u << TUFT_ID_BITS) - 1), SIZES[(key >> TUFT_ID_BITS) & 3u],
		(float)(key >> (TUFT_ID_BITS + 2)) * STEP };
}

// How wide a small plant naturally is, blocks (twice its furthest reach sideways): what picks its cell of SIZES
inline float natural(const flora::Forests &forests, const sprig::Sprig &s)
{
	const flora::Plant &p = forests.of(s.forest).grown(s.id)->voxels;
	return (float)(2 * p.reach + 1) / (float)std::max(1, p.grain);
}

// How tall a small plant naturally is, blocks, as it's drawn (tall)
inline float height(const flora::Forests &forests, const sprig::Sprig &s)
{
	const flora::Plant &p = forests.of(s.forest).grown(s.id)->voxels;
	return tall((float)std::max(1, p.top) / (float)std::max(1, p.grain));
}


} // namespace plants::cells
