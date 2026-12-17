// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v2d.h"
#include <vector>

/*
	Whether a chopped trunk still holds its tree up (sprint 152,
	.agents/planning/sprint-152-felling.md). A tree is built to carry its storms
	with about SAFETY to spare (the uniform stress of tree biomechanics: a trunk
	grows so the wind's stress on it is even), so what's left at a layer must
	still carry that, and its own weight's lean over what's left besides:

		strength · Z_left  <  strength · Z_grown / SAFETY  +  mass · g · lean

	Z is the section's modulus in the way it would go: toward the notch (from
	what's left's middle to what's gone's) and its lean. So a tree goes about
	halfway through, whatever its size (a fat one is more chopping to get
	there); its own weight's lean asks little of a trunk, so only a thin one
	under a heavy crown far off to a side goes much sooner. Later the weather's
	wind is the storm it's built for, and trees go sooner in one. Pure.
*/
namespace fell::judge {

// A tree's sixteenths at one layer of its trunk, each (x, z) in world sixteenths.
using Layer = std::vector<v2s32>;

// What a tree carries over a layer: its mass (kg) and where that's centred (world sixteenths, x and z).
struct Load
{
	double mass;
	double x, z;
};

struct Verdict
{
	bool snaps;
	double way_x, way_z; // the way it goes: a level unit, world x and z
	double used;         // of what's left's strength, the share the tree needs (1 and over: it snaps)
};

// What the tree over a layer asks of what's `left` there, against how it `grown` there: `strength` its wood's in
// tension (Pa), `gravity` (m/s²) what pulls it. Nothing left: it snaps. Throws std::invalid_argument on a layer
// that grew no wood.
Verdict judge(const Layer &left, const Layer &grown, const Load &load, double strength, double gravity);

constexpr double SAFETY = 4;

} // namespace fell::judge
