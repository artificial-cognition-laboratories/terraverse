// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/figure/src/skeleton.h"

/*
	What's held raised to turn a blow (sprint 208): from a pose, the right hand brought up before the chest and what's
	in it laid across the body, its far end up and to the left; the left hand up behind it. Pure, as aim.h is: walking,
	crouching and leaning still show.
*/
namespace figure {

// `up`: how far it's raised (0 not at all, 1 up). `pitch`: the view (radians, + down).
Bones guard(const Bones &posed, float up, float pitch);

} // namespace figure
