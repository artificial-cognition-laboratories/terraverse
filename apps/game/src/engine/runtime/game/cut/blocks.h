// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/build/define/content/nodedef.h"
#include "library/universe/form/shape/shape.h"
#include "library/universe/form/cut/cut.h"

/*
	Blocks placed at sixteenths (sprint 192): any whole, solid block placed by parts (Tab), a half- or quarter-metre
	cube of itself, so nothing built is held to the metre grid. The rules a place is judged by, the same on the server
	(cut/placing.cpp) and on the client that shows where it'll go (client/world/cut/placing.cpp).
*/
namespace cut::blocks {

constexpr s16 SIDE = shape::STEPS; // a block: 16 sixteenths every way
constexpr s16 HALF = SIDE / 2;     // half a block and a quarter: the sizes a block's placed by (Tab: 2026-12-22)
constexpr s16 QUARTER = SIDE / 4;

// Whether a block of these features is placed at sixteenths, as a member: a plain solid cube that doesn't fall, or
// glass (sprint 197: a cut glass block is drawn in its shape, a pane a quarter thick)
inline bool placed(const ContentFeatures &f)
{
	return (f.drawtype == NDT_NORMAL || f.drawtype == NDT_GLASSLIKE) && f.walkable && f.pointable == PointabilityType::POINTABLE && f.liquid_type == LIQUID_NONE &&
			!f.groups.count("falling_node") && !f.groups.count("not_in_creative_inventory");
}

// What a block a placed thing goes into is to it.
enum class Room {
	OPEN,    // nothing's there (air, grass, what gives way)
	SHARED,  // its own kind, with room: it keeps what's there and fills more
	TAKEN,   // cut ground: it becomes the placed thing's, its shape kept (a footing), and the ground's given back
	BLOCKED, // something else, whole, or someone's build
};

struct There
{
	const ContentFeatures &features;
	content_t content;
	const shape::Shape *shape; // none: whole
	bool built;                // holds placed things (their records)
};

inline Room room(const There &there, content_t placing)
{
	if (there.features.buildable_to)
		return Room::OPEN;
	if (!there.shape)
		return Room::BLOCKED;
	if (there.content == placing)
		return Room::SHARED;
	return there.built ? Room::BLOCKED : Room::TAKEN;
}

// What's left of the block at p (its shape; none, whole) with `box` (world sixteenths) carved out of it: the same
// on the server that carves (carving.cpp) and the client that shows it at once (cutting.cpp).
inline shape::Shape carved(const shape::Shape *was, v3s16 p, const peel::Box &box)
{
	const v3s32 base = record::world(p, v3s16(0, 0, 0));
	const v3s32 lo = box.min - base, hi = box.max - base;
	return peel::without(was ? *was : shape::Shape::whole(), v3s16(lo.X, lo.Y, lo.Z), v3s16(hi.X, hi.Y, hi.Z));
}

} // namespace cut::blocks
