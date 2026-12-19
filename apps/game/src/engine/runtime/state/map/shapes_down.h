// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "src/engine/runtime/sim/ground/ground.h"
#include "library/universe/form/shape/shape.h"
#include "src/engine/build/define/content/nodedef.h"
#include <optional>

class Map;

// A column's solid shapes (Map::solidShape), walked down from a node a node at
// a time. A node's shape needs its own ground top and the one under it's, so
// walking down, each top (a dear thing: the columns round it searched) is
// found once rather than twice. `World` is what it reads: the map, or what a
// worker holds in its place (liquids::Snapshot, sprint 133), with getShape,
// groundTop, getNode and getNodeDefManager as the map has them.
template <class World>
class ShapesDownOf
{
public:
	struct Opts
	{
		World &map;
		v3s16 top; // the first node next() gives
	};
	explicit ShapesDownOf(Opts o) : m_map(o.map), m_p(o.top) {}

	// The next node down's solid shape (none: whole, or open)
	std::optional<shape::Shape> next();

private:
	World &m_map;
	v3s16 m_p;
	std::optional<std::optional<ground::Top>> m_here; // m_p's top, when found walking past
};

using ShapesDown = ShapesDownOf<Map>;

template <class World>
std::optional<shape::Shape> ShapesDownOf<World>::next()
{
	const v3s16 p = m_p, under = p - v3s16(0, 1, 0);
	m_p = under;
	std::optional<std::optional<ground::Top>> here;
	here.swap(m_here);
	if (const shape::Shape *s = m_map.getShape(p))
		return *s;
	if (!here)
		here = m_map.groundTop(p);
	if (*here)
		return (*here)->shape(0);
	const MapNode n = m_map.getNode(p);
	if (n.getContent() == CONTENT_IGNORE || m_map.getNodeDefManager()->get(n).walkable)
		return std::nullopt;
	// open: unless smoothed ground below rises into it (kept: the next node's own)
	m_here = m_map.groundTop(under);
	if (*m_here) {
		shape::Shape high = (*m_here)->shape(1);
		if (!high.empty())
			return high;
	}
	return std::nullopt;
}
