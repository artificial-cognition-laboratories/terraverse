// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/aloft.h"
#include "library/universe/entities/movement/movement.h"
#include "library/platform/trace/trace.h"
#include <algorithm>
#include <chrono>

namespace {

constexpr float CLEAR = 16;   // nodes over the land: over trees
constexpr float EVERY = 0.25f; // s between looks

} // namespace

Aloft::Aloft(Opts opts) : o(std::move(opts)) {}

Aloft::~Aloft()
{
	settle();
}

void Aloft::flying(float dtime, v3f at, v3f velocity)
{
	look(dtime, at, velocity);
	// on its own power, only clear of the land: near it, the floor's still waited for
	m_tier = m_clear ? movement::flightTier(velocity.getLength(), m_above, m_tier) : 0;
}

void Aloft::riding(float dtime, v3f at, v3f velocity)
{
	look(dtime, at, velocity);
	// (a machine's held by the land however it's met: its speed counts on the ground too)
	m_tier = movement::flightTier(velocity.getLength(), m_above, m_tier);
}

void Aloft::grounded()
{
	m_clear = false;
	m_above = 0;
	m_tier = 0;
}

void Aloft::settle()
{
	if (m_answer.valid())
		m_answer.wait();
}

float Aloft::nearRange(float wanted) const
{
	return m_tier ? std::min(wanted, movement::FLIGHT_TIERS[m_tier - 1].near) : wanted;
}

void Aloft::look(float dtime, v3f at, v3f velocity)
{
	m_check -= dtime;
	if (m_answer.valid() && m_answer.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
		m_above = m_answer.get();
		m_clear = m_above > CLEAR;
	}
	if (m_check <= 0 && !m_answer.valid()) {
		m_check = EVERY;
		m_answer = m_worker.run([this, at, velocity] {
			TF_ZONE("Body: land below");
			return o.land_below(at, velocity);
		});
	}
}
