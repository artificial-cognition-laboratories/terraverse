// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/platform/base/irrlichttypes.h"
#include <array>
#include <iostream>
#include <unordered_map>

/*
	Plot: the plants a node of ground keeps (sprint 171), on the quarter grid:
	sixteen spots, each a quarter block across, each empty or one plant (an
	index into the crops table) sown at a time. What stage it's at is worked
	out from that and the calendar, never stored: nothing ticks. It takes no
	node: its plants stand in the air over the ground node that keeps it, and
	it goes when that node changes (Map::setNode, MapBlock::copyFrom).
*/
namespace plot {

constexpr int SIDE = 4;              // spots along a node's side
constexpr int SPOTS = SIDE * SIDE;
constexpr u32 WILD = 0xFFFFFFFFu;     // sown: grown as the world made it, fully

struct Spot
{
	u8 plant = 0;  // 0: empty; else its plant in the crops table, counted from 1
	u32 sown = 0;  // game minutes (Crops::now), or WILD
	bool empty() const { return plant == 0; }
	bool operator==(const Spot &o) const { return plant == o.plant && sown == o.sown; }
};

struct Plot
{
	std::array<Spot, SPOTS> spots{};
	u16 tilled = 0; // which spots are tilled (a hoe's: 2026-12-22), a bit each: what a seed takes in
	bool empty() const;
	bool isTilled(int spot) const { return tilled & (1u << spot); }
	bool operator==(const Plot &o) const { return spots == o.spots && tilled == o.tilled; }
};

// Which spot of a node a place on its top is in: x and z from its corner (0..1 each way)
int spotAt(float x, float z);
// The cell a plant `cells` spots across (1, 2 or 4: a quarter, half or whole block) stands in, from its spot: its
// first spot (its lowest x and z) and its corner from its node's (0..1 each way); it's drawn once, by that spot
// (2026-12-22: on the quarter grid, never past its cell)
struct Cell
{
	int first;
	float u, v, size;
};
inline Cell cellOf(int spot, int cells)
{
	const int x = spot % SIDE / cells * cells, z = spot / SIDE / cells * cells;
	return Cell{ z * SIDE + x, (float)x / SIDE, (float)z / SIDE, (float)cells / SIDE };
}
// How many spots across a plant `width` blocks wide takes: a quarter's, a half's or a whole block's
inline int cellsOf(float width)
{
	return width > 0.75f ? 4 : width > 0.375f ? 2 : 1;
}
// Each spot of the cell `cells` across that spot `i` is in (a plant over several takes them all: sown, broken whole)
template <class F>
void eachIn(int i, int cells, const F &f)
{
	const Cell c = cellOf(i, cells);
	for (int z = 0; z < cells; z++)
		for (int x = 0; x < cells; x++)
			f(c.first + z * SIDE + x);
}

// Whether spot `i` draws its plant: it's the first in its cell holding that plant
template <class Same>
bool draws(int i, int cells, const Same &same)
{
	const Cell c = cellOf(i, cells);
	for (int z = 0; z < cells; z++)
		for (int x = 0; x < cells; x++) {
			const int k = c.first + z * SIDE + x;
			if (k == i)
				return true;
			if (same(k))
				return false;
		}
	return true;
}

// A spot's middle, from its node's corner (0..1 each way)
inline float spotX(int spot) { return (spot % SIDE + 0.5f) / SIDE; }
inline float spotZ(int spot) { return (spot / SIDE + 0.5f) / SIDE; }

class Plots
{
public:
	const Plot *get(v3s16 rel) const;
	// An empty plot erases it
	void set(v3s16 rel, const Plot &p);
	void erase(v3s16 rel) { m_plots.erase(key(rel)); }
	bool empty() const { return m_plots.empty(); }
	size_t size() const { return m_plots.size(); }

	template <class F>
	void each(const F &f) const
	{
		for (const auto &[k, p] : m_plots)
			f(unkey(k), p);
	}

	void serialize(std::ostream &os) const;
	void deSerialize(std::istream &is);
	// One plot alone, as TOCLIENT_PLOT carries it
	static void write(std::ostream &os, const Plot &p);
	static Plot read(std::istream &is);

private:
	static u16 key(v3s16 rel);
	static v3s16 unkey(u16 k);
	std::unordered_map<u16, Plot> m_plots; // by the ground node that keeps it
};

} // namespace plot
