// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/physics/rigid/world.h"

// The keys held in a machine's seat as its controls (sprint 143): the pedals and wheel of a car,
// the stick, pedals and throttle of an aircraft. The throttle's a lever: it stays where it's left.
class SeatKeys
{
public:
	struct Held
	{
		bool forward, back, left, right;  // W S A D: pedals and wheel, or the stick
		bool rudder_left, rudder_right;   // [ ]
		bool throttle_up, throttle_down;  // Shift, Ctrl
		bool brake;                       // Space
	};
	physics::Drive read(const Held &keys, float dt);
	float throttle() const { return m_throttle; }

private:
	float m_throttle = 0;
};
