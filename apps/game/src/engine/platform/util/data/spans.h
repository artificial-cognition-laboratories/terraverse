// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <irrTypes.h>
#include <utility>
#include <vector>

/*
	Runs of slots in a list that only grows: one taken where it first fits
	among those given back (joined to their neighbours), else at the end.
	A block's plants (plants::GpuDraw), a block's buffers (GpuBlocks).
*/
class Spans
{
public:
	// The first of `n` slots now taken (the list grows to end() when none free fits)
	u32 take(u32 n);
	void give(u32 first, u32 n);
	u32 end() const { return m_end; }
	// The end drawn back to the last slot taken, the free run before it no longer free (opt-in: some keep tables as
	// long as end() once was): the new end
	u32 trim();
	u32 taken() const { return m_taken; }

private:
	std::vector<std::pair<u32, u32>> m_free; // (first, count), in order
	u32 m_end = 0, m_taken = 0;
};
