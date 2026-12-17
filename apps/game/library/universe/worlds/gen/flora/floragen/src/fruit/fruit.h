// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/graph/graph.h"
#include <array>
#include <cstdint>
#include <vector>

/*
	A fruit's shape (sprint 173): a body turned round its length (squat or long, widest by its stalk or at its end,
	pressed flat to a pod, curved, ribbed), hung on a stalk with a cap of sepals where it meets it, its end blushed
	deeper; alone, or a bunch of them round a stalk of its own. Every fruit of a plant has one Graph::Fruit; a bunch
	is laid as voxels once and placed where the plant bears (Graph::fruits), as a leaf is.

	Floats: this is what's seen, never what decides (where a plant bears, and how much, is its graph's).
*/
namespace flora::fruit {

// How many sixteenths of a block a fruit is its longer way at the least, however small it is: at the world's
// sixteenths a real apple is two voxels, a blob, so a small fruit's drawn bigger, its shape kept, as a voxel game's
// are. Alone it's LEAST (a stalk, a cap, a shape that reads); in a bunch LEAST_BUNCHED, the bunch reading as one (3:
// a round one's a cross of cells, not a cube).
constexpr float LEAST = 5, LEAST_BUNCHED = 3;

struct Cell
{
	std::array<int32_t, 3> at; // from where it hangs, in cells; y up, a tilted one's way out +x
	Part part;                 // Fruit, its stalks Flesh, its cap Leaf
	uint8_t blush;             // 0 .. BLUSHES − 1: how deep it's blushed
};
constexpr int BLUSHES = 4;

// A bunch's cells at `grain` cells to a block, its fruit `across` cells wide (made bigger, its shape kept, if it's
// under the least), in the order they're laid: a cell laid twice keeps the higher ranked part (info().rank), as a
// grid does.
std::vector<Cell> cells(const Graph::Fruit &form, float across, int32_t grain);

} // namespace flora::fruit
