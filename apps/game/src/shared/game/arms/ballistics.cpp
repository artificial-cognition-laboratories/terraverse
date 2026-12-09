// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/shared/game/arms/ballistics.h"

#include <cmath>

namespace ballistics {

Flight step(const Flight &f, const arms::Shot &s, float rho, v3f gravity, float dt)
{
	const float speed = f.vel.getLength();
	const float area = (float)M_PI * s.diameter * s.diameter / 4;
	// the air's drag over its mass: a deceleration against its way
	const v3f drag = speed > 0 ? f.vel * (-0.5f * rho * DRAG * area * speed / s.mass) : v3f(0);
	const v3f vel = f.vel + (drag + gravity) * dt;
	return { f.pos + (f.vel + vel) * (0.5f * dt), vel };
}

float energy(const arms::Shot &s, float speed)
{
	return 0.5f * s.mass * speed * speed;
}

float harm(const arms::Shot &s, float speed)
{
	return speed < SPENT ? 0 : energy(s, speed) / J_PER_HP;
}

} // namespace ballistics
