// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/leaf/leaf.h"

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
		int32_t level;  // 0 a stem, 1 its branches, …; −1 a root (off a stem, down to the ground)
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
		int32_t axis;       // whose tip it flowers at (a fruit: the axis it hangs from)
		int32_t point = -1; // which of its points (−1 its tip)
	};
	struct Flower
	{
		fix raised, head; // voxels: its stalk over the leaves, its head across
	};
	// Its fruit, every one alike (Gene::Berry, Hang, and its form: FruitLong … Bear; fruit/fruit.h draws it)
	struct Fruit
	{
		fix size; // voxels across
		fix hang; // −1 hangs under its tip .. 1 held up over it
		fix length = ONE, pear = 0, flat = 0, curve = 0; // of its width; −1..1; 0..1; 0..1
		int32_t ribs = 0, bunch = 1;
		fix stalk = 0, cap = 0, blush = 0; // of its width; of its width; 0..1
		int32_t bear = 0; // 0 at its tips, 1 along its twigs, 2 on its old wood
	};

	int32_t grain = 1;
	bool woody = false; // its stems are wood (else flesh)
	// A beam ends where its axis's radius falls under this of the beam's start (0: only where it bends, or at its
	// longest): a flared foot narrows fast
	fix narrows = 0;
	leaf::Form leaf{};  // every leaf's
	Flower flower{};    // every flower's
	Fruit fruit{};      // every fruit's
	std::vector<Axis> axes;
	std::vector<Leaf> leaves;
	std::vector<Bud> buds;
	std::vector<Bud> fruits; // where it bears: each a bunch (Fruit::bunch fruits)
};

} // namespace flora
