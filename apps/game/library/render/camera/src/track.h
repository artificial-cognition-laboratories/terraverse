// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/platform/base/irrlichttypes.h"
#include <vector>

namespace camera {

// How a move starts and ends: at its pace, or from and to a standstill.
enum class Ease { Linear, In, Out, InOut };

// A value over a shot: from one to another.
struct Span
{
	float from = 0, to = 0;
};

// A shot's camera, as data. Places are nodes, in the world or from a subject (whoever flies it knows which).
struct Track
{
	float seconds = 1;
	std::vector<v3f> places; // it goes through each, at an even pace; one: it stands there
	std::vector<v3f> looks;  // what it looks at goes through each
	Ease ease = Ease::InOut; // its move, its look, lens and roll alike
	Span lens = { 35, 35 };  // mm, of a full frame (36 mm wide)
	Span roll = { 0, 0 };    // degrees, clockwise
	float shake = 0;         // held in a hand: 0 a tripod, 1 someone walking
	u32 seed = 1;            // which shake
};

// Where a camera is and how it sees.
struct Pose
{
	v3f at;      // nodes
	v3f look;    // a unit vector
	v3f up;      // a unit vector, square to it
	float wide;  // degrees across
};

} // namespace camera
