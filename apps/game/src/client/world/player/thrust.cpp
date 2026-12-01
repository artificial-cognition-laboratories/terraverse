// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/thrust.h"
#include <algorithm>
#include <cmath>

namespace {

constexpr float SLOWEST = 5;      // nodes/s: the throttle's lowest notch
constexpr float LEVELS = 11;      // doublings above it: 10 240 nodes/s, a real world's orbit and past it
constexpr float START = 1;        // a flight starts at 10 nodes/s
constexpr float TAP = 0.25f;      // s: held longer, it sweeps
constexpr float SWEEP = 1 / 0.6f; // doublings/s while held
constexpr float RESPONDS = 2;     // /s: how quickly it's brought to what's asked, thrust allowing
constexpr float MASS = 75;        // kg, a person (movement::Mover's body)
constexpr float DRAG_AREA = 0.7f; // m²: a drag coefficient times the area shown
constexpr float HOVER_TO = 30, THROWN_FROM = 60; // nodes/s: let go slower, it's held up; faster, it coasts (between, less)
constexpr float SINKS = 1;        // nodes/s: let go slow, it settles to this, so it comes down to land

// The most its thrust pushes (nodes/s²) set to fly at `cruise`: 4 g low and slow, growing with the setting so
// even the top's reached in ten seconds or so (100 g there: it's a game's thrust, not a person's).
float most(float cruise)
{
	return std::clamp(cruise * 0.5f, 40.f, 1000.f);
}

// `want` (nodes/s²) no more than `limit` long.
v3f capped(v3f want, float limit)
{
	const float l = want.getLength();
	return l > limit ? want * (limit / l) : want;
}

} // namespace

void Thrust::start()
{
	m_level = START;
	m_holding = 0;
	m_was = 0;
}

float Thrust::cruise() const
{
	return SLOWEST * std::exp2(m_level);
}

v3f Thrust::step(v3f velocity, v3f look, v3f side, const Keys &keys, const physics::Here &h, float dt)
{
	throttle(keys.faster, keys.slower, dt);
	const float speed = velocity.getLength();
	const float pull = h.gravity.getLength();
	const v3f up = pull > 1e-3f ? h.gravity * (-1 / pull) : v3f(0, 1, 0);
	const v3f drag = velocity * (-0.5f * h.air * speed * DRAG_AREA / MASS);
	const v3f free = h.gravity + drag; // what it'd do with no thrust at all
	v3f ask = look * keys.ahead + side * keys.right + up * keys.up;
	if (ask.getLengthSQ() > 1)
		ask.normalize();
	v3f push;
	if (keys.brake)
		push = velocity * -RESPONDS - free;
	else if (ask.getLengthSQ() > 1e-4f)
		push = (ask * cruise() - velocity) * RESPONDS - free;
	else { // let go: it keeps going, only the air slowing it. Slow, it's held up to a gentle sink (only up and
		// down: never braked); fast, nothing holds it (it's thrown)
		const float rising = velocity.dotProduct(up);
		push = up * (((-SINKS - rising) * RESPONDS - free.dotProduct(up)) * std::clamp((THROWN_FROM - speed) / (THROWN_FROM - HOVER_TO), 0.f, 1.f));
	}
	return velocity + (free + capped(push, most(cruise()))) * dt;
}

void Thrust::throttle(bool faster, bool slower, float dt)
{
	const int now = faster == slower ? 0 : faster ? 1 : -1;
	if (now != 0 && now != m_was) { // a press: the next notch that way
		m_level = now > 0 ? std::floor(m_level + 1e-3f) + 1 : std::ceil(m_level - 1e-3f) - 1;
		m_holding = 0;
	} else if (now != 0) {
		m_holding += dt;
		if (m_holding > TAP)
			m_level += now * SWEEP * dt;
	}
	m_level = std::clamp(m_level, 0.f, LEVELS);
	m_was = now;
}
