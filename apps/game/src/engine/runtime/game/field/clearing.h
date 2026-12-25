// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/game/crops/crops.h"
#include <vector>

/*
	What breaking plants by size clears (2026-12-24): the cell `cells` spots across round the spot aimed at (Tab: a
	quarter, half or whole block), every plant with a spot in it gone whole, over all its own spots. The same on the
	server that breaks them (Field::broken) and the client that shows it at once (field::Hands).
*/
namespace field {

struct Cleared
{
	plot::Plot plot;                 // what's left
	std::vector<plot::Spot> plants;  // each plant gone, once
};

inline Cleared cleared(const crops::Crops &crops, const plot::Plot &was, int spot, int cells)
{
	Cleared out{ was, {} };
	plot::eachIn(spot, cells, [&](int k) {
		const plot::Spot s = out.plot.spots[k];
		if (s.empty())
			return;
		const crops::Plant *plant = crops.of(s);
		out.plants.push_back(s);
		// (a plant over several spots goes whole: each of its cell's holding it)
		plot::eachIn(k, plant ? plot::cellsOf(plant->width) : 1, [&](int j) {
			if (out.plot.spots[j] == s)
				out.plot.spots[j] = {};
		});
	});
	return out;
}

} // namespace field
