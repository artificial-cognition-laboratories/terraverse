// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/render/camera/src/trail.h"
#include <cmath>

namespace camera {

v3f Trail::step(const v3f &at, float dt)
{
	if (!m_at || m_lag <= 0) {
		m_at = at;
		return at;
	}
	// a spring that never overshoots, worked out exactly, so it's the same at any frame rate
	const float w = 2 / m_lag, fall = std::exp(-w * dt);
	const v3f off = *m_at - at;
	const v3f push = (m_speed + off * w) * dt;
	m_speed = (m_speed - push * w) * fall;
	m_at = at + (off + push) * fall;
	return *m_at;
}

} // namespace camera
