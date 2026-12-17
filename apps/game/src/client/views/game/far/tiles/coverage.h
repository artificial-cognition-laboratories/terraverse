// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace far {

/*
	Which map blocks the near world draws: the far view's boundary. Each map
	block column (x, z in blocks) holds the blocks of it the near world has
	(a mesh, or air, which needs none), each on its own: a block between two
	it has may still be waiting for its mesh, and the far land shows there
	till it isn't. The far view draws everything else (far/mask.h). Made by ClientMap as it picks what to
	draw, with the same range test, so the two always agree on a block: the
	edge is the blocks' own square one, never a circle cut through them.

	A block in range that isn't meshed yet isn't the near world's: the far
	land shows there until it is. Its column's noted as waiting (sprint 164):
	the near world's land there isn't whole, so the far view's finest tile is
	built for it (far/mask.h: Mask::covers).
*/
class Coverage
{
public:
	void clear()
	{
		m_columns.clear();
		m_waiting.clear();
	}
	void add(v3s16 block);
	// A block in range not drawn yet (no mesh, and not air)
	void wait(v3s16 block) { m_waiting.insert(v2s16(block.X, block.Z)); }
	// The draw list is made again: what's here is the near world's now.
	void done() { m_generation++; }
	// What another made taken: the near world's now
	void take(Coverage &&made)
	{
		m_columns = std::move(made.m_columns);
		m_waiting = std::move(made.m_waiting);
		m_generation++;
	}

	const std::unordered_map<v2s16, std::vector<s16>> &columns() const { return m_columns; }
	// The columns with a block in range still waiting for its mesh
	const std::unordered_set<v2s16> &waiting() const { return m_waiting; }
	// Changes each time it's made again.
	uint64_t generation() const { return m_generation; }

private:
	std::unordered_map<v2s16, std::vector<s16>> m_columns; // each column's blocks (y)
	std::unordered_set<v2s16> m_waiting;
	uint64_t m_generation = 0;
};

} // namespace far
