// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/sim/machines/workshop/limits.h"
#include "library/universe/entities/movement/movement.h"
#include "library/universe/physics/physics.h"
#include <cmath>

namespace workshop {

namespace {
// Sixteenths a jump's planned to land with to spare.
constexpr int TO_SPARE = 3;
}

navigate::Able limits(float gravity)
{
	const movement::Gait gait;
	navigate::Able able;
	able.step = (int)(physics::World::Opts{}.step_up * navigate::STEPS);
	able.jump = (int)(gait.jump * navigate::STEPS) - TO_SPARE;
	able.haul = (int)std::lround(movement::MOST_REACH * navigate::STEPS);
	able.leaps = gait.jump;
	able.walk = gait.walk;
	able.run = gait.walk * movement::RUN;
	able.pushes = gait.push_on;
	able.brakes = gait.brake;
	able.hard = movement::HARD_LANDING;
	return able.pulled(gravity);
}

} // namespace workshop
