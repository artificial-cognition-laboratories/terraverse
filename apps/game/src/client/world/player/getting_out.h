// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/physics/rigid/world.h"
#include "library/universe/form/shape/shape.h"
#include <functional>
#include <optional>

// Where a driver's feet go as they get out of a machine (sprint 142): beside it, on the side they're
// looking to, clear of all of it. They used to get up where they sat, shut in its frame.
namespace getting_out {

struct Opts
{
	physics::Pose machine;
	aabb3f extent{ v3f(0) }; // all of it (nodes, its frame)
	v3f seat;       // its frame
	v3f facing;     // the seat's front (its frame)
	v3f look;       // which way they're looking (the world's)
	std::function<bool(v3s16)> solid;   // no standing in it
	std::function<float(v3s16)> filled; // how high what's in one that isn't solid comes, 0..1 of it
};

// Its frame and its wheels, out to the tyres' sides (nodes, its frame). What swings on a hinge isn't counted.
aabb3f extent(const physics::Assembly &a);

// How high the highest of it comes, 0..1 of its node.
float height(const shape::Shape &s);

// The side looked to, else the other, else behind, else ahead: the first with room to stand. None: nowhere.
std::optional<v3f> place(const Opts &o);

} // namespace getting_out
