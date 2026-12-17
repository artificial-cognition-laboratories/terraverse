// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"

namespace figure {

struct Bones; // (skeleton.h)

// The seat a body's in, as its figure sees it: which way it faces and its up (unit vectors, the figure's frame).
struct Seat
{
	v3f ahead{ 0, 0, 1 }, up{ 0, 1, 0 };
};

// Sat in it (sprint 142): leaning back, legs out ahead, hands up on a wheel, turned and tipped as the seat
// is, its head to the view (`pitch`, radians, + down). A placeholder, hand-set, for a recorded one to take its place.
Bones seated(const Bones &asked, const Seat &seat, float pitch);

} // namespace figure
