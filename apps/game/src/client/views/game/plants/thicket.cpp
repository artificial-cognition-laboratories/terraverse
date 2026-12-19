// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/plants/thicket.h"
#include "src/client/views/game/plants/catalogue.h"
#include "src/client/views/game/plants/found.h"
#include "src/client/views/game/plants/place.h"
#include "src/engine/platform/util/math/numeric.h"
#include <cmath>

namespace plants {

namespace {

// Its middle's share of how far it reaches across (its stems; the leaves round them bend)
const float MIDDLE = 0.45f;
// The least a plant stands and spreads (nodes, its box's half across) for its middle to push: a bush, not a flower
const float TALL = 0.8f, WIDE = 0.4f;
// Nodes round a body a plant's foot is looked for
const float ROUND = 3;

aabb3f turnedBox(const aabb3f &box, const core::matrix4 &m);

} // namespace

v3f Thicket::into(const Body &body) const
{
	v3f out(0);
	for (const Standing &p : o.found.near({ body.feet }, ROUND)) {
		if (p.sprig.crown())
			continue;
		const std::optional<Catalogue::Held> held = o.catalogue.held(p.sprig.forest, p.sprig.id, Catalogue::Kind::Whole, 16);
		if (!held)
			continue; // (not made yet: not drawn either)
		// its box in nodes, from its foot node's middle
		const aabb3f box = turnedBox(held->made->box, standing(p.sprig, p.floor));
		const v3f half = box.getExtent() / 2;
		if (box.MaxEdge.Y - box.MinEdge.Y < TALL || std::min(half.X, half.Z) < WIDE)
			continue;
		const v3f mid = intToFloat(p.foot, 1) + box.getCenter();
		const float foot = intToFloat(p.foot, 1).Y + box.MinEdge.Y;
		if (body.feet.Y > foot + (box.MaxEdge.Y - box.MinEdge.Y) * 0.8f || body.feet.Y + body.height < foot)
			continue; // (over it, or under)
		v3f across(body.feet.X - mid.X, 0, body.feet.Z - mid.Z);
		const float apart = across.getLength(), reach = MIDDLE * std::min(half.X, half.Z) + body.radius;
		if (apart >= reach)
			continue;
		across = apart > 1e-3f ? across / apart : v3f(1, 0, 0);
		out += across * ((reach - apart) * held->made->firm);
	}
	return out;
}

namespace {

// A box through a transform, as the box round its corners
aabb3f turnedBox(const aabb3f &box, const core::matrix4 &m)
{
	v3f corners[8];
	box.getEdges(corners);
	v3f first = corners[0];
	m.transformVect(first);
	aabb3f out(first);
	for (v3f c : corners) {
		m.transformVect(c);
		out.addInternalPoint(c);
	}
	return out;
}

} // namespace

} // namespace plants
