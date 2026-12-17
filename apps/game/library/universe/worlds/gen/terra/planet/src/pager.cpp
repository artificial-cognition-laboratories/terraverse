// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/planet/src/pager.h"
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>

namespace planet {

Pager::Pager(Atlas &atlas, Hooks hooks) :
	m_atlas(atlas), m_hooks(std::move(hooks)),
	m_needed((size_t)Atlas::SLOTS * Atlas::SLOTS, -std::numeric_limits<double>::infinity())
{
}

bool Pager::all()
{
	std::vector<Atlas::TileId> tiles;
	for (int b = 0; b < m_atlas.bodies(); b++)
		for (const Atlas::TileId &t : m_atlas.allTiles(b))
			tiles.push_back(t);
	if (tiles.size() > m_needed.size())
		return false;
	for (size_t s = 0; s < tiles.size(); s++) {
		m_atlas.put((int)s, tiles[s]);
		m_needed[s] = std::numeric_limits<double>::infinity();
		m_hooks.moved((int)s);
	}
	return true;
}

void Pager::keep(const std::vector<Point> &points, double now)
{
	std::unordered_map<std::string, Last> last;
	for (const Point &p : points) {
		const auto was = m_last.find(p.who);
		const bool seen = was != m_last.end();
		if (!p.where && !seen)
			continue; // in the seam, and never seen: nowhere to keep
		if (!p.where) {
			// in the seam: where it last was, still led on
			lead(was->second.body, was->second.at, was->second.velocity, now);
			last[p.who] = was->second;
			continue;
		}
		const Where &w = *p.where;
		terragen::Atlas::Vec v{ 0, 0, 0 };
		if (seen && was->second.body == w.body && now > was->second.when) {
			const double dt = now - was->second.when;
			v = { (w.at.x - was->second.at.x) / dt, (w.at.y - was->second.at.y) / dt, (w.at.z - was->second.at.z) / dt };
			if (std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z) >= FASTEST)
				v = { 0, 0, 0 }; // a jump, not a flight
		}
		lead(w.body, w.at, v, now);
		last[p.who] = { w.body, w.at, now, v };
	}
	m_last = std::move(last);
}

void Pager::lead(int body, const terragen::Atlas::Vec &at, const terragen::Atlas::Vec &v, double now)
{
	for (const Atlas::TileId &t : m_atlas.tilesNear(body, at, AROUND))
		need(t, now);
	const double speed = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
	if (speed <= 1)
		return;
	// along its way, a point every AROUND blocks: the circles round them meet
	const int points = (int)std::ceil(speed * LEAD / AROUND);
	for (int k = 1; k <= points; k++) {
		const double ahead = LEAD * k / points;
		for (const Atlas::TileId &t : m_atlas.tilesNear(body, { at.x + v.x * ahead, at.y + v.y * ahead, at.z + v.z * ahead }, AROUND))
			need(t, now);
	}
}

int Pager::need(const Atlas::TileId &tile, double now)
{
	if (const std::optional<int> slot = m_atlas.slotOf(tile)) {
		m_needed[*slot] = now;
		return *slot;
	}
	// an empty slot; else the one needed longest ago that empties, so long as it
	// isn't needed now (a fast flight fills the window in seconds)
	const std::vector<std::optional<Atlas::TileId>> window = m_atlas.window();
	int chosen = -1;
	for (int s = 0; s < (int)window.size() && chosen < 0; s++)
		if (!window[s])
			chosen = s;
	while (chosen < 0) {
		int oldest = -1;
		for (int s = 0; s < (int)window.size(); s++)
			if (m_needed[s] < now && (oldest < 0 || m_needed[s] < m_needed[oldest]))
				oldest = s;
		if (oldest < 0)
			throw std::runtime_error("planet::Pager: the window is full: every one of its " +
					std::to_string(window.size()) + " slots holds a tile needed now");
		if (m_hooks.empty(oldest))
			chosen = oldest;
		else
			m_needed[oldest] = now; // in use: try it again later
	}
	m_atlas.put(chosen, tile);
	m_needed[chosen] = now;
	m_hooks.moved(chosen);
	return chosen;
}

Atlas::Node Pager::node(const Atlas::Cell &cell, double now)
{
	for (const Atlas::TileId &t : m_atlas.tilesNear(cell.body, m_atlas.body(cell.body).centre(cell), AROUND))
		need(t, now);
	need(m_atlas.tileOf(cell), now); // (a cell high above the ground is in its column's tile)
	return m_atlas.node(cell);
}

} // namespace planet
