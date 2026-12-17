// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/physics/src/flight/propeller.h"
#include <algorithm>
#include <cmath>

namespace physics {
namespace {

constexpr float PI_F = 3.14159265f;
// what of the shaft's power ends up in the air it throws (a good fixed-pitch prop's, roughly)
constexpr float EFFICIENCY = 0.8f;

} // namespace

float thrust(float power, float pace, float density, float radius)
{
	if (power <= 0 || density <= 0 || radius <= 0)
		return 0;
	const float disc = PI_F * radius * radius;
	const float p = power * EFFICIENCY;
	const float v = std::max(pace, 0.f);
	// what it costs to pull t: t times the speed the air goes through its disc
	const auto costs = [&](float t) { return t * (v + 0.5f * (-v + std::sqrt(v * v + 2 * t / (density * disc)))); };
	// standing, it pulls (2ρAP²)^⅓: no more at any pace
	float lo = 0, hi = std::cbrt(2 * density * disc * p * p);
	for (int i = 0; i < 24; i++) {
		const float mid = 0.5f * (lo + hi);
		(costs(mid) < p ? lo : hi) = mid;
	}
	return lo;
}

} // namespace physics
