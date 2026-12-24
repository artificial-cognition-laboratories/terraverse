// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/build/define/content/nodedef.h"
#include "library/universe/form/shape/shape.h"
#include "library/universe/form/cut/cut.h"
#include <algorithm>
#include <optional>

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

// Whether a dig by parts carves into a block of these features: a cube of something (ground, rock, a block built),
// never what's drawn as itself (furniture, a torch, a plant), which a dig takes whole.
inline bool carvable(const ContentFeatures &f)
{
	return (f.drawtype == NDT_NORMAL || f.drawtype == NDT_GLASSLIKE || f.drawtype == NDT_ALLFACES) && f.walkable &&
			f.diggable && f.liquid_type == LIQUID_NONE;
}

// The grid a size lies on, by height, from the level they stand at (sixteenths in its metre, a quarter's multiple:
// sprint 202). Across, every size lies on the world's metre; up, its rows start where their feet are, so whatever
// quarter they stand on is a whole step of it.
inline s32 onGrid(s32 c, s32 size, s32 rise)
{
	const s32 from = c - rise;
	return (from >= 0 ? from / size : -((-from + size - 1) / size)) * size + rise;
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

// What's left of the block at p (its shape; none, whole) with `box` (world sixteenths) carved out of it, as much of
// it as is in that block (a metre off the grid is in two): the same on the server that carves (carving.cpp) and the
// client that shows it at once (cutting.cpp).
inline shape::Shape carved(const shape::Shape *was, v3s16 p, const peel::Box &box)
{
	const v3s32 base = record::world(p, v3s16(0, 0, 0));
	const auto in = [](s32 v) { return (s16)std::clamp<s32>(v, 0, SIDE - 1); };
	const v3s32 lo = box.min - base, hi = box.max - base;
	return peel::without(was ? *was : shape::Shape::whole(), v3s16(in(lo.X), in(lo.Y), in(lo.Z)), v3s16(in(hi.X), in(hi.Y), in(hi.Z)));
}

// What the block at p becomes with `box` (world sixteenths) placed into it, as much of it as is in that block: from
// nothing if it's open, else what's there kept and more filled. None if any of it's filled already. The same on the
// server that places (cut/placing.cpp) and the client that shows it at once (client/world/cut/placing.cpp).
inline std::optional<shape::Shape> laid(const shape::Shape *was, Room room, v3s16 p, const peel::Box &box)
{
	if (room == Room::BLOCKED)
		return std::nullopt;
	shape::Shape s = room == Room::OPEN || !was ? shape::Shape() : *was;
	const v3s32 base = record::world(p, v3s16(0, 0, 0));
	const s32 x0 = std::max(box.min.X, base.X) - base.X, x1 = std::min(box.max.X, base.X + SIDE - 1) - base.X;
	if (x0 > x1)
		return s;
	// a row at a time: the run along x it fills
	const uint16_t run = uint16_t(((1u << (x1 - x0 + 1)) - 1) << x0);
	for (s32 y = std::max(box.min.Y, base.Y); y <= std::min(box.max.Y, base.Y + SIDE - 1); y++)
		for (s32 z = std::max(box.min.Z, base.Z); z <= std::min(box.max.Z, base.Z + SIDE - 1); z++) {
			const uint16_t row = s.row(y - base.Y, z - base.Z);
			if (row & run)
				return std::nullopt;
			s.setRow(y - base.Y, z - base.Z, row | run);
		}
	return s;
}

} // namespace cut::blocks
