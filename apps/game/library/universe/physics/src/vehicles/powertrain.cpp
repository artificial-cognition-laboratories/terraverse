// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/physics/src/vehicles/powertrain.h"
#include <algorithm>
#include <cmath>

namespace physics {

namespace {

// An engine's torque at a share of its most revs, against its most torque: full in the middle, 0.8 at either end.
float curve(float revs)
{
	constexpr float PEAK = 0.66f;
	return revs < PEAK ? 0.8f + 0.2f * revs / PEAK : 1 - 0.2f * (revs - PEAK) / (1 - PEAK);
}

} // namespace

Powertrain::Powertrain(Opts opts) : o(std::move(opts)) {}

float Powertrain::step(float throttle, float rim, float dt)
{
	constexpr float CHANGES = 0.15f;         // s, with nothing pushing
	constexpr float UP = 0.92f, DOWN = 0.7f; // of a gear's most: changed up from this, down under this of the one below's
	constexpr float IDLE = 0.15f;            // of its most revs: its clutch slips under this
	constexpr float HOLDS_BACK = 0.1f;       // of its most torque, let go of at its most revs
	const float pace = std::fabs(rim);
	m_changing = std::max(0.f, m_changing - dt);
	if (throttle < 0 || rim < 0) {
		m_gear = 0; // back: as the first
	} else if (m_changing == 0) {
		const size_t was = m_gear;
		if (m_gear + 1 < o.gears.size() && pace > o.gears[m_gear] * UP)
			m_gear++;
		else if (m_gear > 0 && pace < o.gears[m_gear - 1] * DOWN)
			m_gear--;
		if (m_gear != was)
			m_changing = CHANGES;
	}
	if (m_changing > 0)
		return 0;
	// (power = torque × revs, and at the most revs the curve's at 0.8)
	const float most = o.power / (0.8f * o.gears[m_gear]);
	const float revs = pace / o.gears[m_gear];
	if (throttle == 0)
		return rim == 0 ? 0 : -std::copysign(most * HOLDS_BACK * std::min(revs, 1.f), rim);
	// never against wheels still rolling the other way: that's the brakes' to stop (driven back
	// on top of them, a strong one sliding round a turn lost its grip and spun)
	constexpr float ROLLING = 0.5f; // m/s, as the driver's
	if (throttle * rim < 0 && pace > ROLLING)
		return 0;
	return revs >= 1 && throttle * rim > 0 ? 0 : throttle * most * curve(std::clamp(revs, IDLE, 1.f));
}

} // namespace physics
