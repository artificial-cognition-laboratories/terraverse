// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/fixed/fixed.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/sphere.h"
#include <array>
#include <cstdint>

namespace terragen {

/*
	The warp lakes and rivers are read through: how far a place is moved
	before its lake or river is looked up, so their outlines wander off the
	cells' triangles and straight runs (a third of a cell in waves two cells
	long, a sixteenth in waves half a cell long). Smooth, so read off a lattice
	STEP blocks apart (base/lattice.h), each node exact, kept by the thread
	that read it: within a quarter block of the noise (sprint 141, phase 6).
	ground() warps by it and unwarped() takes it back off, so both read this.
*/
class Warp
{
public:
	struct Opts
	{
		uint32_t seed;
		int32_t meander;  // waves round the equator
		int64_t radius;   // blocks
	};
	explicit Warp(Opts o);
	// along x, y, z: cells (fixed)
	// (`width`: the blocks (fixed) a read stands for; wider than STEP, exactly)
	std::array<fix, 3> at(const Place &p, int64_t width = 0) const;
	static constexpr int64_t STEP = 8; // blocks

private:
	std::array<fix, 3> exact(const Place &p) const;
	uint32_t m_seed;
	int32_t m_meander;
	int64_t m_nodes;
	uint64_t m_owner;
};

} // namespace terragen
