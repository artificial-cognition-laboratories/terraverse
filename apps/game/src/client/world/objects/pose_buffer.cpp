// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/objects/pose_buffer.h"

#include <quaternion.h>
#include <algorithm>

namespace objects {

namespace {
v3f turned(v3f a, v3f b, float t);
} // namespace

void PoseBuffer::heard(v3f position, v3f rotation, v3f velocity, double now)
{
	if (!m_poses.empty()) {
		const double gap = now - m_poses.back().when;
		if (gap <= 0) {
			m_poses.back() = { position, rotation, velocity, now };
			return;
		}
		m_gap += (std::min(gap, MOST) - m_gap) * 0.2; // (lately: one late pose doesn't move it far)
	}
	m_poses.push_back({ position, rotation, velocity, now });
	while (m_poses.size() > KEPT)
		m_poses.pop_front();
}

std::pair<v3f, v3f> PoseBuffer::at(double now) const
{
	const double when = now - std::clamp(m_gap * 1.5, LEAST, MOST);
	const Pose &newest = m_poses.back();
	if (when >= newest.when) {
		const float on = (float)std::min(when - newest.when, AHEAD);
		return { newest.position + newest.velocity * on, newest.rotation };
	}
	if (when <= m_poses.front().when)
		return { m_poses.front().position, m_poses.front().rotation };
	size_t i = 1;
	while (m_poses[i].when < when)
		i++;
	const Pose &a = m_poses[i - 1], &b = m_poses[i];
	const float t = (float)((when - a.when) / (b.when - a.when));
	return { a.position + (b.position - a.position) * t, turned(a.rotation, b.rotation, t) };
}

namespace {

// Between two turns (degrees, as an object's), the shortest way.
v3f turned(v3f a, v3f b, float t)
{
	core::quaternion qa(a * core::DEGTORAD), qb(b * core::DEGTORAD), q;
	q.slerp(qa, qb, t);
	v3f out;
	q.toEuler(out);
	return out * core::RADTODEG;
}

} // namespace

} // namespace objects
