// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/sim/water/region.h"
#include "src/client/render/map/clientmap.h"
#include "src/engine/runtime/state/map/shapes_down.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"

namespace liquids {

namespace {
// how far past the box a river's rise is read: a node beside it, in a block beside, blended with the blocks round that
constexpr s16 RIVERS_REACH = 1;
} // namespace

Region::Region(Opts o) :
	m_ndef(o.map.getNodeDefManager()),
	m_atlas(o.map.getAtlas()),
	m_around(blocks::Around::box(o.map, o.low, o.high)),
	m_surface(o.held.surface),
	m_rises(o.held.rises)
{
	const v3s16 reach(RIVERS_REACH, RIVERS_REACH, RIVERS_REACH), lo = o.low - reach, hi = o.high + reach;
	if (o.held.rivers)
		for (s16 z = lo.Z; z <= hi.Z; z++)
			for (s16 y = lo.Y; y <= hi.Y; y++)
				for (s16 x = lo.X; x <= hi.X; x++)
					if (auto r = o.held.rivers->find(v3s16(x, y, z)); r != o.held.rivers->end())
						m_rivers.insert(*r);
}

void Region::shed()
{
	m_around.shed();
	Rivers().swap(m_rivers);
	m_rises.reset();
	std::unordered_map<v3s16, std::optional<ground::Top>>().swap(m_surfaces);
	std::unordered_map<v3s16, std::optional<shape::Shape>>().swap(m_solid);
}

std::optional<ground::Top> Region::groundTop(v3s16 p)
{
	// (as Map::groundTop, from what's held)
	if (getShape(p) || getShape(p + v3s16(0, 1, 0)))
		return std::nullopt;
	const auto get = [&](v3s16 q) { return ground::seen(getNode(q), getShape(q)); };
	const auto cube = [&](v3s16 q) { return m_atlas && m_atlas->cut({ q.X, q.Y, q.Z }).has_value(); };
	const auto rise = [&](v3s16 q) { return m_around.rise(q); };
	const auto memo = [&](v3s16 q, const auto &work) {
		auto found = m_surfaces.find(q);
		if (found == m_surfaces.end())
			found = m_surfaces.emplace(q, work()).first;
		return found->second;
	};
	return ground::Ground(*m_ndef).top(get, cube, rise, p, memo);
}

const std::optional<shape::Shape> &Region::solidShape(v3s16 p)
{
	auto found = m_solid.find(p);
	if (found == m_solid.end())
		found = m_solid.emplace(p, ShapesDownOf<Region>({ /*map*/ *this, /*top*/ p }).next()).first;
	return found->second;
}

} // namespace liquids
