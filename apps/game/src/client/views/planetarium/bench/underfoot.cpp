// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/planetarium/bench/underfoot.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include <algorithm>
#include <cmath>

namespace planetarium {

namespace {

// Read again once the camera's moved this share of how far it's looking from (or come this much nearer)
constexpr double AGAIN = 0.05;
// Columns read as wide as this share of how far it looks from: the ground's lie there, not a boulder's
constexpr double WIDTH = 1.0 / 64;
// How fast it eases to what was read (to 63%, seconds)
constexpr double EASE = 0.25;

} // namespace

double Underfoot::at(const std::shared_ptr<const terragen::World> &world, const OrbitCamera::Vec &up, double altitude, double dt)
{
	if (!world)
		return m_ground;
	const double moved = std::hypot(up.x - m_read.x, up.y - m_read.y, up.z - m_read.z) * world->code().size / (2 * M_PI);
	if (!m_wanted || moved > altitude * AGAIN || altitude < m_readFrom * (1 - AGAIN * 4)) {
		const double scale = 1 << 20;
		const terragen::Place place = terragen::placeOf((int64_t)(up.x * scale), (int64_t)(up.y * scale), (int64_t)(up.z * scale));
		const terragen::World::Coarse coarse(*world, std::max<int64_t>(1, (int64_t)(altitude * WIDTH)), false);
		const terragen::Ground g = world->ground(place, world->sunlight(place, std::nullopt));
		const int32_t top = g.kind == terragen::Water::None ? g.terrain : std::max(g.terrain, g.water);
		const bool first = !m_wanted;
		m_wanted = std::max(0.0, (double)top);
		m_read = up;
		m_readFrom = altitude;
		if (first)
			m_ground = *m_wanted;
	}
	m_ground += (*m_wanted - m_ground) * (1 - std::exp(-std::max(dt, 0.0) / EASE));
	return m_ground;
}

} // namespace planetarium
