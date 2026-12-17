// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/fixed/fixed.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/sphere.h"
#include <cstdint>

/*
	A lattice round the sphere (sprint 141, phase 6): the cube's six faces,
	each split into nodes² by straight lines of its plane (gnomonic), so a node
	on an edge is the same direction from either face, and what's read between
	nodes is seamless. What a column reads of something smooth is worked out at
	the nodes and read straight between the four round it.
*/
namespace terragen::lattice {

// A place's face (0..5: its biggest axis, and that's sign) and where on it,
// in nodes from the face's corner (fixed)
struct OnFace
{
	int face;
	int64_t a, b;
};
OnFace onFace(const Place &p, int64_t nodes);
// A node's direction
Place nodeAt(int face, int64_t i, int64_t j, int64_t nodes);
// Nodes along a face for about `step` blocks between them, on a planet `radius` blocks
inline int64_t nodesFor(int64_t radius, int64_t step) { return radius * 2 / step > 1 ? radius * 2 / step : 1; }

// The four nodes round a place and how far between them (fixed)
struct Cell
{
	int face;
	int64_t i, j;
	fix u, v;
	uint64_t key(int64_t di, int64_t dj) const { return (uint64_t)face << 60 | (uint64_t)(i + di) << 30 | (uint64_t)(j + dj); }
};
Cell cellOf(const Place &p, int64_t nodes);
// straight between four values
inline int64_t lerp(const Cell &c, int64_t x00, int64_t x10, int64_t x01, int64_t x11)
{
	const int64_t lo = x00 + mulShift(x10 - x00, c.u, FRAC), hi = x01 + mulShift(x11 - x01, c.u, FRAC);
	return lo + mulShift(hi - lo, c.v, FRAC);
}

} // namespace terragen::lattice
