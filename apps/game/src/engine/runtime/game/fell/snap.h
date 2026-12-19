// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/game/fell/trees.h"
#include "src/engine/runtime/state/map/block/mapnode.h"

namespace fell {

// A tree that's snapped (sprint 152): which, what its trunk's made of, the layer it broke at (world sixteenths:
// what's over it goes) and which way it goes (a level unit, world x and z).
struct Snap
{
	Trees::Tree tree;
	content_t wood;
	s32 layer;
	double way_x, way_z;
};

} // namespace fell
