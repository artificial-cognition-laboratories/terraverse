// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/fauna/faunagen/src/rig/pose.h"
#include "library/universe/entities/fauna/faunagen/src/rig/rig.h"

/*
	A body's shape as a field (voxel/model.cpp's): each bone a round, a
	squircle (an ellipse squared off, as blocks want) tapering from one girth
	to the other with rounded ends, and its distance from a point. Inside is
	negative.
*/
namespace fauna::shape {

// A placed bone's frame: x its side, y its top, z along it from `from`.
struct Frame
{
	v3f from, side, tall, dir;
	float length;
	v3f local(v3f p) const;      // a point, into the frame
	v3f world(v3f l) const;      // and out
	v3f turnIn(v3f n) const;     // a direction, into the frame
	v3f turnOut(v3f n) const;    // and out
};
Frame frame(const Placed &p);

// A bone's girths as drawn in cubes of `grain`: no thinner than two cubes across (an ear, one).
struct Round
{
	Girth from, to;
	float blend; // m: how far it's rounded into its parent where they join
};
Round round(const Bone &bone, float grain);

// How far `p` is outside the bone (m; negative inside).
float distance(const Frame &f, const Round &r, v3f p);
// The smooth least of two distances, rounding the corner where they meet by `k` (m).
float blend(float a, float b, float k);

} // namespace fauna::shape
