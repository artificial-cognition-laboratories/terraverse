// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/life/flora/leaf/leaf.h"

/*
	A plant as it grew: what the grower decided, kept, so everything else
	(its voxels, its blocks, its meshes, its far silhouette) is derived from
	one description.

	Its axes are the stems and their branches, each a line of points with
	its radius there; its leaves are where each leaf grows and which way;
	its buds where it flowers. In its own voxels (`grain` to a block's
	side), from its foot, y up; the wind blows toward +x.
*/
namespace flora {

struct Graph
{
	struct Point
	{
		V at;
		fix radius; // voxels
	};
	struct Axis
	{
		int32_t parent; // the axis it grows from, or −1: a stem from the foot
		int32_t joint;  // which of its parent's points it leaves from (−1: a stem)
		int32_t level;  // 0 a stem, 1 its branches, …
		V from;
		std::vector<Point> points; // a voxel apart, from `from` out
	};
	struct Leaf
	{
		V at, out; // where it grows, its way (a unit)
		fix size;  // voxels long, its stalk not counted
		int32_t axis, point; // what it grows on: an axis, and which of its points
	};
	struct Bud
	{
		V at;
		int32_t axis; // whose tip it flowers at
	};
	struct Flower
	{
		fix raised, head; // voxels: its stalk over the leaves, its head across
	};
	// Its fruit, every one alike (Gene::Berry, Hang)
	struct Fruit
	{
		fix size; // voxels across
		fix hang; // −1 hangs under its tip .. 1 held up over it
	};

	int32_t grain = 1;
	bool woody = false; // its stems are wood (else flesh)
	leaf::Form leaf{};  // every leaf's
	Flower flower{};    // every flower's
	Fruit fruit{};      // every fruit's
	std::vector<Axis> axes;
	std::vector<Leaf> leaves;
	std::vector<Bud> buds;
	std::vector<Bud> fruits; // the tips it bears at
};

// A fruit's box from its tip, voxels: its half-width, and its bottom and top over the tip. A held-up one (a grain's
// head) is longer and narrower; every drawing of a plant reads this one shape.
struct FruitBox
{
	fix half, from, to;
};
inline FruitBox fruitBox(const Graph::Fruit &f)
{
	const fix up = f.hang > 0 ? f.hang : 0;
	const fix tall = f.size + 3 * (int64_t)f.size * up / 2 / 65536, wide = f.size - (int64_t)f.size * up / 2 / 65536;
	const fix from = f.hang > 0 ? (fix)((int64_t)f.size * up / 4 / 65536) : -tall; // (a hanging one under its tip)
	return { std::max<fix>(wide / 2, 1 << 15), from, from + std::max<fix>(tall, 1 << 16) };
}

} // namespace flora
