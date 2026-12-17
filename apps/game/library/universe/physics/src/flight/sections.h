// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/physics/src/flight/aero.h"
#include <map>
#include <utility>
#include <vector>

/*
	How aero reads a shape (sprint 103, split out in 143): its boxes as cells,
	cut into slices across its front, each slice's runs along the chord
	joined into sections, and each section measured as a wing's would be.
*/
namespace physics::sections {

struct Cells
{
	int lo[3], hi[3]; // half open
};

struct Column
{
	int f, lo, hi; // along the chord; across it, half open
};

// What's joined in one slice: a run along the chord, one piece across it at each step.
struct Section
{
	std::vector<Column> columns;
	int wing = -1;
	int flo() const { return columns.front().f; }
	int fhi() const { return columns.back().f + 1; }
	int nlo() const
	{
		int v = columns[0].lo;
		for (const Column &c : columns)
			v = std::min(v, c.lo);
		return v;
	}
	int nhi() const
	{
		int v = columns[0].hi;
		for (const Column &c : columns)
			v = std::max(v, c.hi);
		return v;
	}
};

struct Slice
{
	float area, chord_at, across_at, along_at, incidence, camber, thickness, chord;
};

// The pieces across the chord at each step along it, in one slice.
std::vector<Section> sectionsOf(std::map<int, std::vector<std::pair<int, int>>> &columns);
// A section as a wing's: its area, slope, camber, thickness and quarter chord.
Slice measure(const Section &s, float cell);
// Each way its cells show along each axis: how much, and where its middle is.
void silhouettes(const std::vector<Cells> &cells, float cell, const aabb3f &whole, Aero &out);
// What it drags like each way along each axis (Aero::drags), by how its surface meets the air and
// rubs along it; after silhouettes, whose areas it reads.
void drags(const std::vector<Cells> &cells, float cell, Aero &out);

} // namespace physics::sections
