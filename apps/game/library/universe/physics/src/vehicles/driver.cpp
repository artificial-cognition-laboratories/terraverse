// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/physics/src/vehicles/driver.h"
#include <algorithm>
#include <cmath>

namespace physics {

namespace {

// `from` moved toward `to`, at most that far.
float toward(float from, float to, float most)
{
	return from + std::clamp(to - from, -most, most);
}

} // namespace

const Driver::Controls &Driver::step(const Drive &keys, float pace, float dt)
{
	constexpr float PRESS = 1 / 0.4f, LIFT = 1 / 0.1f; // the throttle's, /s
	constexpr float BRAKES = 1 / 0.15f;                // the brake's
	constexpr float ROLLING = 0.5f;                    // m/s: the other way's braked to this, then it's driven
	constexpr float STANDS = 0.3f, HELD = 0.4f;        // let go of at a standstill, the brake's held this much: no creeping
	// against the way it's going is the brake
	const bool against = keys.forward * pace < 0 && std::fabs(pace) > ROLLING;
	const float gas = against ? 0 : keys.forward;
	const bool less = std::fabs(gas) < std::fabs(m_now.throttle) || gas * m_now.throttle < 0;
	m_now.throttle = toward(m_now.throttle, gas, (less ? LIFT : PRESS) * dt);
	const float stop = against ? std::fabs(keys.forward) : keys.forward == 0 && std::fabs(pace) < STANDS ? HELD : 0;
	m_now.brake = toward(m_now.brake, stop, BRAKES * dt);
	m_now.handbrake = keys.brake;

	// as far as its tyres can turn it at this pace (a circle at SIDEWAYS), and the SLIP they need to
	constexpr float LOCK = 0.6f, SIDEWAYS = 8, SLIP = 0.06f; // rad, m/s², rad
	constexpr float TURNS = 0.6f / 0.3f;                     // rad/s: to the lock in 0.3 s
	const float most = std::min(LOCK, std::atan(SIDEWAYS * o.wheelbase / std::max(pace * pace, 0.01f)) + SLIP);
	m_now.steer = toward(m_now.steer, keys.right * most, TURNS * dt);
	return m_now;
}

} // namespace physics
