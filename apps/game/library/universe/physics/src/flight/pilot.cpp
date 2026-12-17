// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/physics/src/flight/pilot.h"
#include <algorithm>
#include <cmath>

namespace physics {
namespace {

// seconds the stick takes across its whole throw, pushed and let go (it's
// sprung back to the middle), and the engine to spool up and down
constexpr float STICK = 0.3f, CENTRES = 0.2f, SPOOLS = 1.2f, IDLES = 0.6f;

float toward(float now, float to, float up, float back, float dt);

} // namespace

const Pilot::Controls &Pilot::step(const Drive &keys, float dt)
{
	m_now.pitch = toward(m_now.pitch, keys.forward, STICK, CENTRES, dt);
	m_now.roll = toward(m_now.roll, keys.right, STICK, CENTRES, dt);
	m_now.yaw = toward(m_now.yaw, keys.rudder, STICK, CENTRES, dt);
	m_now.throttle = toward(m_now.throttle, keys.throttle, SPOOLS, IDLES, dt);
	return m_now;
}

float Pilot::at(Stick s) const
{
	constexpr float Controls::*BY[] = { &Controls::pitch, &Controls::roll, &Controls::yaw };
	return m_now.*BY[size_t(s)];
}

namespace {

// Moved toward `to`: across a whole unit in `up` seconds going out from
// nothing, in `back` coming back toward it.
float toward(float now, float to, float up, float back, float dt)
{
	const bool out = std::abs(to) > std::abs(now) && (to == 0 || now == 0 || (to > 0) == (now > 0));
	const float most = dt / (out ? up : back);
	return now + std::clamp(to - now, -most, most);
}

} // namespace
} // namespace physics
