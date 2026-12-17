// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/physics/src/rigid/world.h"

namespace physics {

// A driver's keys as their feet and hands (sprint 142): pedals pressed and a wheel turned over
// a moment, not on and off. The server's and the driver's own client's both step one.
class Driver
{
public:
	struct Opts { float wheelbase; }; // nodes from its front axle to its back
	explicit Driver(Opts opts) : o(opts) {}

	struct Controls
	{
		float throttle = 0;  // -1 back .. 1
		float brake = 0;     // 0 .. 1
		float handbrake = 0; // 0 .. 1
		float steer = 0;     // radians, + right: a wheel's midway between its front two
	};
	// `pace`: how fast it goes ahead (m/s).
	const Controls &step(const Drive &keys, float pace, float dt);

private:
	Opts o;
	Controls m_now;
};

} // namespace physics
