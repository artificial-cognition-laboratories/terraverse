// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/physics/src/flight/jet.h"
#include <algorithm>
#include <cmath>

namespace physics::jet {

namespace {

// s: how long it takes to come most of the way (a turbojet of the Sabre's day took several
// seconds from idle to full; down's quicker, the fuel cut)
constexpr float UP = 2.5f, DOWN = 1.2f;

} // namespace

float thrust(float rated, float spool, float density)
{
	if (rated <= 0 || spool <= 0 || density <= 0)
		return 0;
	// the air it swallows (and so throws) goes as the air's density; its push as the square of
	// how fast it's turning, roughly (a compressor's flow and the speed it throws it at, both)
	return rated * spool * spool * (density / SEA_LEVEL);
}

float spooled(float spool, float throttle, float dt)
{
	const float to = std::clamp(throttle, 0.f, 1.f);
	const float tau = to > spool ? UP : DOWN;
	return to + (spool - to) * std::exp(-dt / tau);
}

} // namespace physics::jet
