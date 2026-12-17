// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/fauna/faunagen/src/rig/rig.h"

/*
	A leg reaching for where its foot is (inverse kinematics). Two bones by
	the triangle they make; a third, the long foot bone of a hoofed or toed
	leg, held at an angle the other two decide, so the whole leg folds as
	one (a hind leg's cannon stays parallel to its thigh: the pantograph
	real legs are).
*/
namespace fauna {

// Where a leg's joints are, from the body down.
struct LegPoints
{
	v3f top, knee, hock, ankle; // hock == ankle for a leg without a meta bone
};

namespace reach {

// The middle joint of two bones (`first` from `root`, `second` to `end`), bent toward `bend`.
// Out of reach, they reach straight that way as far as they go.
v3f twoBones(v3f root, v3f end, float first, float second, v3f bend);

// A leg from `top` (its shoulder or hip) to `ankle`. `ahead` is the body's forward, `down` its
// down: knees bend ahead on a hind leg (and a bird's) and elbows behind on a front one.
LegPoints leg(const Rig &rig, const Leg &leg, v3f top, v3f ankle, v3f ahead, v3f down);

} // namespace reach

} // namespace fauna
