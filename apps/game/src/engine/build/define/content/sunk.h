// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/build/define/content/nodedef.h"

/*
	A block drawn from a shape, sunk (sprint 202): put over ground cut lower than its block's floor, it's drawn and
	boxed lowered onto it by quarters, so it sits on what's under it wherever the land lies. Kept in its param2's bits
	4–5 (4dir's facing is bits 0–1, a door's open bit 2). Read where its boxes are made (mapnode.cpp: collision,
	pointing, its outline) and where its mesh is drawn (content_mapblock.cpp); set where it's put (interact/pieces.h).
*/
namespace sunk {

constexpr u8 MASK = 0x30, SHIFT = 4;
constexpr s16 STEP = 4;     // sixteenths: a quarter
constexpr s16 MOST = 3 * STEP; // three quarters: any lower, it'd be in the block under

// Whether a block of these features sinks: one drawn from a shape, turned by 4dir.
inline bool sinks(const ContentFeatures &f)
{
	return f.drawtype == NDT_MESH && f.param_type_2 == CPT2_4DIR;
}

// How far it's sunk, sixteenths.
inline s16 depth(const ContentFeatures &f, u8 param2)
{
	return sinks(f) ? (s16)(((param2 & MASK) >> SHIFT) * STEP) : 0;
}

// Its param2 sunk by `sixteenths` (a quarter's multiple, up to MOST), its other bits kept.
inline u8 with(u8 param2, s16 sixteenths)
{
	return (u8)((param2 & ~MASK) | (((sixteenths / STEP) & 3) << SHIFT));
}

} // namespace sunk
