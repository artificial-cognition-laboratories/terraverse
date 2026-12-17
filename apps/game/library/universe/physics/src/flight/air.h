// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/physics/src/flight/aero.h"
#include "library/universe/physics/src/flight/flaps.h"
#include "library/universe/physics/src/rigid/jolt.h"
#include <Jolt/Physics/Body/Body.h>
#include <vector>

namespace physics::detail::air {

// A push on a body, where it acts.
struct Push
{
	Vec3 force;
	RVec3 at;
};

// The air's push on a moving body (sprint 143, out of world.cpp): its drag each way it goes, and
// each of its surfaces' lift and drag as its flaps bend it. `q` is half the air's density.
std::vector<Push> on(const JPH::Body &body, const Aero &aero, const std::vector<Bend> &bends, float q);

} // namespace physics::detail::air
