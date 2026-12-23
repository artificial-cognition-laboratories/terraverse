// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/fauna/faunagen/src/rig/rig.h"
#include "library/universe/entities/fauna/faunagen/src/voxel/shape.h"
#include <cstdint>

/*
	A cube's colour, as pixel art is painted: from a few colours (the coat's,
	and a shade either side of each), the back's giving way to the belly's
	through a dithered seam rather than a blend, each cube flecked a shade
	lighter or darker than its neighbours. The eyes are the model's (they're
	found, not painted).
*/
namespace fauna::paint {

struct Cube
{
	int x, y, z;   // where it is in its grid
	v3f at;        // its middle, standing (m, the body's frame)
	int bone;      // what it rides
};

uint32_t colour(const Rig &rig, const Coat &coat, const shape::Frame &bone, const shape::Round &round, const Cube &cube, float grain);

// A cube's fleck: its shade a little either way, by its place (as every cube's colour is flecked).
float fleck(int x, int y, int z);
// A colour shaded: each channel by `by`.
uint32_t shaded(uint32_t rgb, float by);

// What an eye is: one dark cube.
constexpr uint32_t EYE = 0x16120f;

} // namespace fauna::paint
