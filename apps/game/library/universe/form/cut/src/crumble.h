// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/form/cut/src/peel.h"
#include "library/universe/form/shape/shape.h"
#include <functional>
#include <vector>

/*
	What falls when a cube's carved out (2026-12-24): the support a dig took away, looked at only round the hole.
	Two rules, both of cut ground (natural ground with a shape), never of anything whole or built:

	- loose matter can't hang: a run of loose cells (soil, sand, gravel) with nothing under it and nothing resting on
	  it, at most a metre tall, falls. Rock holds an overhang.
	- a piece held by nothing falls: cut ground next to the hole that reaches nothing fixed (a whole block, a build,
	  what isn't here) and is less than a metre of cells all told. Anything bigger counts as held.

	Pure: it reads the ground through a View and says which sixteenths go; the server takes them out. TEMP(2026-12-24):
	what falls is taken away, until gravity and the flow of matter move it.
*/
namespace crumble {

// What a node is, to the rules.
enum class Kind : unsigned char {
	EMPTY, // nothing that holds: air, plants, liquid
	LOOSE, // cut ground of loose matter: its cells by `filled`
	CUT,   // cut ground of anything else
	FIXED, // whole, built, furniture, not loaded: holds everything touching it
};

struct View
{
	std::function<Kind(v3s16 node)> node;
	std::function<bool(v3s16 node, v3s16 cell)> filled; // asked only of LOOSE and CUT nodes
};

constexpr size_t HELD = shape::CELLS; // cells a piece reaches to count as held: a metre's
constexpr size_t HANG = shape::STEPS; // cells tall a loose run is at most to fall: a metre

// The sixteenths (world) that fall now `box` (world sixteenths) has been carved out of the ground `view` reads.
std::vector<v3s32> falls(const View &view, const peel::Box &box);

} // namespace crumble
