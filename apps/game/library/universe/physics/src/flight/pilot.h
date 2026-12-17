// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/physics/src/rigid/world.h"

namespace physics {

// A pilot's keys as their hands and feet (sprint 143): the stick and pedals moved over a moment
// and centred when let go, and the engine coming up to the throttle's lever. The server's and the
// pilot's own client's both step one, as with Driver.
class Pilot
{
public:
	struct Controls
	{
		float pitch = 0, roll = 0, yaw = 0; // -1 .. 1: the stick pushed, to the right; the right pedal
		float throttle = 0;                 // 0 .. 1: what the engine gives
	};
	const Controls &step(const Drive &keys, float dt);
	float at(Stick s) const;
	const Controls &controls() const { return m_now; }

private:
	Controls m_now;
};

} // namespace physics
