// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/physics/src/rigid/jolt.h"
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>

namespace physics::detail {

// A hinge between two of an assembly's live bodies, its root `at`: free (a
// wheel's, a door's, rubbing as hard as its friction), or held by a motor to
// where its pilot puts it (sprint 143: a control surface, physics/flight.h).
Ref<HingeConstraint> hingeOf(BodyInterface &bodies, const Hinge &h, const Placed &at, BodyID a, BodyID b);
// A body hinged to the world (sprint 156): free about its axis, held every other way.
Ref<HingeConstraint> pinOf(BodyInterface &bodies, const Pin &p, BodyID body);

} // namespace physics::detail
