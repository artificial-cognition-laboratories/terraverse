// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/faunagen/flight.h"
#include <algorithm>
#include <cmath>

namespace lab::faunagen {

namespace {
constexpr float CRUISE = 1.3f;   // of its gliding speed
constexpr float HIGH = 12;       // of its height: how high it circles
constexpr float WIDE = 25;       // of its body's length: its circle's radius
constexpr float LAUNCH = 1.0f;   // s: from standing to its cruising speed
constexpr float ACCEL = 1.2f;    // g: the most its speed changes
constexpr float THERE = 0.03f;   // m: landed, within this of where it was sent

v3f flatOf(v3f v);
} // namespace

Flight::Flight(Opts opts) : m_rig(opts.rig) {}

void Flight::up(v3f hips, float heading)
{
	m_flying = true;
	m_stage = Stage::Rising;
	m_risen = 0;
	m_at = hips;
	m_velocity = v3f(0, 0, 0);
	m_heading = heading;
	m_floor = hips.Y - m_rig.legs.front().joint.Y;
}

void Flight::down(v3f to)
{
	if (!m_flying)
		return;
	m_stage = Stage::Landing;
	m_to = to;
}

v3f Flight::below() const
{
	return v3f(m_centre.X, 0, m_centre.Z);
}

Flight::Now Flight::step(float dt, const fauna::Ground &ground)
{
	if (!m_flying)
		return Now{ m_at, m_heading, v3f(0, 0, 0), false };
	const float vg = fauna::Flyer::glide(m_rig), cruise = CRUISE * vg;
	const float body = (m_rig.chest - m_rig.rump).getLength(), stand = m_rig.legs.front().joint.Y;
	const float altitude = m_floor + stand + HIGH * m_rig.height, radius = WIDE * body;
	const v3f ahead(std::sin(m_heading), 0, std::cos(m_heading)), right(std::cos(m_heading), 0, -std::sin(m_heading));
	m_risen += dt;

	// what it wants to be doing, by its stage
	v3f want;
	if (m_stage == Stage::Rising) {
		want = ahead * (cruise * std::min(m_risen / LAUNCH, 1.0f)) + v3f(0, 0.5f * vg, 0);
		if (m_at.Y >= altitude) {
			m_stage = Stage::Circling;
			m_centre = flatOf(m_at) + right * radius;
		}
	} else if (m_stage == Stage::Circling) {
		// round to its right, held to its circle and its height
		const v3f out = flatOf(m_at - m_centre);
		const float r = std::max(out.getLength(), 1e-3f);
		const v3f along = v3f(-out.Z, 0, out.X) / r; // (clockwise from above: turning right)
		want = along * cruise - out / r * ((r - radius) * 0.5f) + v3f(0, (altitude - m_at.Y) * 0.5f, 0);
	} else {
		// to where it was sent, slowing as it comes, down to stand there
		const v3f off = flatOf(m_to - m_at);
		const float d = off.getLength(), floor = ground(m_to.X, m_to.Z) + stand;
		const float speed = std::min(cruise, d * 0.8f);
		want = (d > 1e-4f ? off / d * speed : v3f(0, 0, 0)) + v3f(0, -(m_at.Y - floor) / std::max(d / std::max(speed, 0.1f), 0.4f), 0);
		if (d < THERE && m_at.Y - floor < THERE) {
			m_flying = false;
			m_at = v3f(m_to.X, floor, m_to.Z);
			return Now{ m_at, m_heading, v3f(0, 0, 0), true };
		}
	}
	// its speed changes no faster than it can
	const v3f change = want - m_velocity;
	const float most = ACCEL * fauna::GRAVITY * dt;
	m_velocity += change.getLength() > most ? change * (most / change.getLength()) : change;
	m_at += m_velocity * dt;
	const float floor = ground(m_at.X, m_at.Z) + stand;
	m_at.Y = std::max(m_at.Y, floor); // (never into the ground)
	if (std::hypot(m_velocity.X, m_velocity.Z) > 0.05f)
		m_heading = std::atan2(m_velocity.X, m_velocity.Z);
	return Now{ m_at, m_heading, m_velocity, false };
}

namespace {
v3f flatOf(v3f v)
{
	return v3f(v.X, 0, v.Z);
}
} // namespace

} // namespace lab::faunagen
