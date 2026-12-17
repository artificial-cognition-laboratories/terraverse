// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/universe/physics/rigid/world.h"

/*
	Flying by thrust (1 Dec, replacing sprint 59's push that grew the longer it was held): a speed it's set to
	fly at, raised by Shift and lowered by Ctrl a notch a press (each a doubling, from 5 m/s to 10 km/s) or swept
	while held, and kept when they're let go, as a throttle is. A direction asked (along the view, beside it,
	up or down against the pull) flies it that way at that speed, as hard as its thrust will push: gravity and
	the air act all the while, so low down the air holds it back and high up nothing does. Asked nothing, it
	coasts, the air alone slowing it: slow, it's held up all but a gentle sink; fast, it goes as it's thrown, round the planet if it's
	fast enough. The brake pushes against its motion to a stop, and holds it there.
*/
class Thrust
{
public:
	// What's held this step: `ahead`, `right`, `up` −1..1 each (up: against the pull), and the throttle's keys.
	struct Keys
	{
		float ahead = 0, right = 0, up = 0;
		bool faster = false, slower = false, brake = false;
	};

	// Flying from now: the speed set back to where flights start.
	void start();
	// Its velocity after a step of `dt` (nodes/s): `look` and `side` the view's ahead and right, `h` the pull and
	// air where it is.
	v3f step(v3f velocity, v3f look, v3f side, const Keys &keys, const physics::Here &h, float dt);
	float cruise() const; // the speed it's set to fly at (nodes/s)

private:
	void throttle(bool faster, bool slower, float dt);

	float m_level = 1;   // doublings above the slowest setting
	float m_holding = 0; // s a throttle key's been held (past a tap, it sweeps)
	int m_was = 0;       // which was held last step: +1 faster, −1 slower
};
