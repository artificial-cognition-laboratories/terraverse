// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/sim/water/surface.h"
#include "src/client/world/sim/water/parts.h"
#include "src/client/views/game/far/land/terrain.h"
#include "library/universe/matter/fill/fill.h"
#include "library/platform/trace/trace.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include <algorithm>
#include <cmath>

namespace liquids {

namespace {
int64_t keyOf(s16 x, s16 z) { return ((int64_t)x << 32) | (uint32_t)(int32_t)z; }
} // namespace

RiverSurface::RiverSurface(Opts o) :
	m_atlas(o.atlas),
	m_horizon(o.horizon),
	m_worlds(o.atlas.bodies()),
	m_field({ /*column*/ [this](int32_t x, int32_t z) -> std::optional<rivers::Base> {
		const planet::Atlas::Node at{ x, 0, z };
		const std::optional<terragen::Place> place = m_atlas.place(at);
		const std::optional<int> body = m_atlas.bodyAt(at);
		if (!place || !body)
			return std::nullopt;
		const terragen::World &w = world(*body);
		std::optional<rivers::Base> b = rivers::baseOf(w, w.ground(*place, w.sunlight(*place, std::nullopt)), *place);
		if (b)
			b->surface += m_horizon.water_level;
		return b;
	} }),
	m_rises(std::make_shared<const std::unordered_map<int32_t, rivers::Rise>>()),
	m_runner("River surface")
{}

RiverSurface::~RiverSurface()
{
	m_runner.wait();
}

void RiverSurface::rose(const std::vector<std::pair<int32_t, rivers::Rise>> &cells)
{
	if (cells.empty())
		return;
	auto next = std::make_shared<std::unordered_map<int32_t, rivers::Rise>>(*m_rises);
	for (const auto &[cell, r] : cells)
		(*next)[cell] = r;
	m_rises = std::move(next);
}

RiverSurface::Read RiverSurface::known(s16 x, s16 z, const RiverRises &rises) const
{
	const std::optional<std::optional<rivers::Base>> kept = m_field.kept(x, z);
	if (!kept) {
		std::lock_guard<std::mutex> hold(m_asked_lock);
		m_asked.insert(keyOf(x, z));
		return {};
	}
	if (!*kept)
		return { true, std::nullopt };
	return { true, rivers::Field::sixteenths(**kept, [&](int32_t cell) -> std::optional<rivers::Rise> {
		if (!rises)
			return std::nullopt;
		auto it = rises->find(cell);
		return it == rises->end() ? std::nullopt : std::optional<rivers::Rise>(it->second);
	}) };
}

std::optional<float> RiverSurface::at(s16 x, s16 z, const RiverRises &rises) const
{
	return m_field.at(x, z, [&](int32_t cell) -> std::optional<rivers::Rise> {
		if (!rises)
			return std::nullopt;
		auto it = rises->find(cell);
		return it == rises->end() ? std::nullopt : std::optional<rivers::Rise>(it->second);
	});
}

std::unordered_set<v3s16> RiverSurface::takeLearnt()
{
	std::unordered_set<v3s16> out;
	if (!m_runner.idle())
		return out;
	m_runner.wait(); // (idle: rethrows what it threw)
	out.swap(m_learnt);
	std::vector<int64_t> asked;
	{
		std::lock_guard<std::mutex> hold(m_asked_lock);
		asked.assign(m_asked.begin(), m_asked.end());
		m_asked.clear();
	}
	if (!asked.empty()) {
		m_runner.start([this, asked = std::move(asked)] {
			TF_ZONE("River surface: columns");
			for (int64_t k : asked) {
				const s16 x = (s16)(k >> 32), z = (s16)(int32_t)(uint32_t)k;
				m_field.base(x, z);
				// (every block of its column near: the drawing's asked again, whichever it was)
				m_learnt.insert(v3s16(getContainerPos(x, MAP_BLOCKSIZE), 0, getContainerPos(z, MAP_BLOCKSIZE)));
			}
		});
	}
	return out;
}

const terragen::World &RiverSurface::world(int body) const
{
	std::lock_guard<std::mutex> hold(m_worlds_lock);
	std::shared_ptr<const terragen::World> &w = m_worlds.at(body);
	if (!w)
		w = terragen::worldFor(far::codeOf(m_horizon, m_atlas, body));
	return *w;
}

std::optional<float> besideSurface(const RiverSurface &surface, const RiverRises &rises, s16 x, s16 z, bool wait)
{
	float sum = 0;
	int n = 0;
	for (const v3s16 &d : SIDES) {
		const std::optional<float> e = wait ? surface.at(x + d.X, z + d.Z, rises) : surface.known(x + d.X, z + d.Z, rises).surface;
		if (e) {
			sum += *e;
			n++;
		}
	}
	return n ? std::optional<float>(sum / n) : std::nullopt;
}

float HeldWater::top(u8 param2, v3s16 q) const
{
	// a river's at its field, where its surface is this node's (a cave held under a river's table isn't)
	if (!(param2 & fill::LAKE) && surface) {
		const std::optional<float> s = wait ? surface->at(q.X, q.Z, rises) : surface->known(q.X, q.Z, rises).surface;
		if (s && fill::surface::within(*s, q.Y))
			return *s;
	}
	// a lake's at its level, risen by its block's
	const float rise = (param2 & fill::LAKE) && rivers ? riseAt(*rivers, q) : 0;
	return q.Y * 16 + std::clamp(16 + rise, 0.0f, 16.0f);
}

} // namespace liquids
