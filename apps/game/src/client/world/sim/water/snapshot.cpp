// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/sim/water/snapshot.h"
#include "src/client/world/sim/water/faces.h"
#include "src/client/world/sim/water/grid.h"
#include "src/client/render/map/clientmap.h"
#include "src/shared/map/shapes_down.h"
#include "library/world/planet/atlas.h"

namespace liquids {

namespace {
// how far round the block a river's rise is read: a node beside it, in a block beside, blended with the blocks round that
constexpr s16 RIVERS_REACH = 2;
} // namespace

Snapshot::Snapshot(Opts o) :
	m_ndef(o.map.getNodeDefManager()),
	m_atlas(o.map.getAtlas()),
	m_around(blocks::Around::of(o.map, o.blockpos)),
	m_surface(o.held.surface),
	m_rises(o.held.rises)
{
	for (s16 z = -RIVERS_REACH; z <= RIVERS_REACH; z++)
		for (s16 y = -RIVERS_REACH; y <= RIVERS_REACH; y++)
			for (s16 x = -RIVERS_REACH; x <= RIVERS_REACH; x++)
				if (auto r = o.held.rivers->find(o.blockpos + v3s16(x, y, z)); r != o.held.rivers->end())
					m_rivers.insert(*r);
	const v3s16 base = o.blockpos * MAP_BLOCKSIZE;
	auto own = [&](v3s16 p) {
		if (o.grid.owns(p))
			m_owned.insert(p);
	};
	for (const auto &[k, s] : o.nodes) {
		const v3s16 p = base + keys::rel(k);
		own(p);
		for (v3s16 d : SIDES)
			own(p + d);
	}
}

std::optional<ground::Top> Snapshot::groundTop(v3s16 p)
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

const std::optional<shape::Shape> &Snapshot::solidShape(v3s16 p)
{
	auto found = m_solid.find(p);
	if (found == m_solid.end())
		found = m_solid.emplace(p, ShapesDownOf<Snapshot>({ /*map*/ *this, /*top*/ p }).next()).first;
	return found->second;
}

} // namespace liquids
