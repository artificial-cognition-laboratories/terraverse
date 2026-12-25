// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/build/make/place/terra_flora.h"

/*
	A tree's leaves in the map (2026-12-24): its crown's cells (flora::crown, quarter blocks) turned as it stands and
	laid as core:plant_leaf, cut to them, coloured its leaves'. Wood always has a node: a leaf goes only where no wood
	is, a tree's own or its neighbour's, and two trees' leaves in one node are one node of both. So where trees meet,
	the land's the same whichever was laid first.
*/
namespace terra {

// Its leaves stood at `foot` as `pose` says, each node they reach and its cells there
std::map<v3s16, shape::Shape> leafShapes(const flora::Grown &plant, v3s16 foot, const sprig::Sprig &pose);

// Its leaves between the nodes `lo` and `hi` laid into `vm`: in what's open (`open`), or another tree's leaves
void placeLeaves(const flora::Grown &plant, const flora::Colours &colours, v3s16 foot, const sprig::Sprig &pose, v3s16 lo,
		v3s16 hi, const PlantBlocks &blocks, MMVManip &vm, const Open &open, std::map<v3s16, shape::Shape> &shapes);

} // namespace terra
