// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/common/vec.h"
#include "library/universe/worlds/gen/flora/floragen/src/graph/part.h"
#include <vector>

/*
	A leaf's shape: a stalk and a blade. The blade is an outline (how wide
	along its length, where widest, how it closes), cut by teeth, lobes,
	splits and holes, or made of leaflets in rows (feathered) or in a fan;
	bent down along its length, cupped across it. Every leaf of a plant has
	one Form; each is placed by where it grows, its way and its length.
*/
namespace flora::leaf {

using terragen::fix;

struct Form
{
	fix stalk;      // of its length
	fix width;      // its blade's, of its length
	fix widest;     // where along it, 0 base .. 1 tip
	fix point;      // under 1 sharp, over 1 blunt
	fix heart, teeth, lobes, cut, splits, holes; // genes of those names
	int32_t compound; // 0 one blade, 1 feathered, 2 a fan
	int32_t leaflets;
	fix droop, curl, variegate;
	int32_t thick;  // voxels deep
};

struct Cell
{
	V at;
	Part part;
};

// The voxels of one leaf from `at`, its way `out` (a unit), `size` voxels long, in the order they're laid.
std::vector<Cell> cells(const Form &form, V at, V out, fix size);

} // namespace flora::leaf
