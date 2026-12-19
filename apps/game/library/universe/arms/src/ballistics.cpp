// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/arms/src/ballistics.h"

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

v3f strayed(v3f dir, float degrees, std::mt19937 &random)
{
	if (degrees <= 0)
		return dir;
	const v3f side = std::fabs(dir.Y) < 0.99f ? dir.crossProduct(v3f(0, 1, 0)).normalize() : v3f(1, 0, 0);
	const v3f up = side.crossProduct(dir).normalize();
	std::uniform_real_distribution<float> turn(0, 2 * (float)M_PI), out(0, 1);
	const float r = std::tan(degrees * (float)M_PI / 180) * std::sqrt(out(random)), a = turn(random);
	return (dir + side * (r * std::cos(a)) + up * (r * std::sin(a))).normalize();
}

} // namespace ballistics
