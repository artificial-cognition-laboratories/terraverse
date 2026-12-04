// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/seat_keys.h"
#include <algorithm>

namespace {

constexpr float LEVER = 0.5f; // of the throttle's travel a second, held

float axis(bool plus, bool minus) { return (plus ? 1.f : 0.f) - (minus ? 1.f : 0.f); }

} // namespace

physics::Drive SeatKeys::read(const Held &k, float dt)
{
	m_throttle = std::clamp(m_throttle + axis(k.throttle_up, k.throttle_down) * LEVER * dt, 0.f, 1.f);
	physics::Drive d;
	d.forward = axis(k.forward, k.back);
	d.right = axis(k.right, k.left);
	d.brake = k.brake ? 1.f : 0.f;
	d.rudder = axis(k.rudder_right, k.rudder_left);
	d.throttle = m_throttle;
	return d;
}
