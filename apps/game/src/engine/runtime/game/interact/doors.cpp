// Terraverse: doors (sprint 199). See doors.h.
#include "src/engine/runtime/game/interact/doors.h"

#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/game/interact/interact.h"
#include <cmath>

namespace interact::doors {

namespace {

// To the right of someone looking along a 4dir facing (0 +z, 1 +x, 2 −z, 3 −x): x is right of z, as the world's
// left-handed axes have it.
v3f rightOf(u8 facing);

// What a door's param2 is turned to: a quarter about its hinge, opening or closing. A box along the −z edge turned
// by one (facedir 1, rotateXZBy(−90)) lies along the −x edge: the two share the −x end, so a door hinged at its
// left (its −x end, seen from −z) opens by one and closes by three, and one hinged at its right the other way.
u8 turned(u8 param2, ContentFeatures::Swings swings);

} // namespace

Placing placing(const NodeDefManager &ndef, MapNode n, v3s16 at, const Put &put)
{
	const v3f eye = put.eye, look = put.look;
	const ContentFeatures &f = ndef.get(n);
	Placing out{ .lower = n };
	if (put.high && !f.high.empty())
		out.lower.setContent(ndef.getId(f.high));
	if (f.swings != ContentFeatures::Swings::NO && !f.mirror.empty()) {
		// aimed right of its middle: whether the look turns right of the way to its middle
		const v3f to = intToFloat(at, BS) - eye;
		const v3f right = rightOf(n.param2 & 0x03);
		const v2f ahead = v2f(to.X, to.Z).normalize(), seen = v2f(look.X, look.Z).normalize();
		if (seen.X * right.X + seen.Y * right.Z > ahead.X * right.X + ahead.Y * right.Z)
			out.lower.setContent(ndef.getId(f.mirror));
	}
	const ContentFeatures &lower = ndef.get(out.lower);
	if (!lower.upper.empty()) {
		out.upper_at = at + v3s16(0, 1, 0);
		out.upper = MapNode(ndef.getId(lower.upper), n.param1, out.lower.param2);
	}
	return out;
}

std::optional<v3s16> partner(const NodeDefManager &ndef, Map &map, v3s16 p)
{
	const ContentFeatures &f = ndef.get(map.getNode(p));
	const bool lower = !f.upper.empty();
	if (!lower && f.lower.empty())
		return std::nullopt;
	const v3s16 other = p + v3s16(0, lower ? 1 : -1, 0);
	const ContentFeatures &o = ndef.get(map.getNode(other));
	if (o.name != (lower ? f.upper : f.lower))
		return std::nullopt; // (set apart by something else: a mod's world.set)
	return other;
}

bool use(ServerEnvironment &env, const NodeDefManager &ndef, v3s16 p, v3f eye)
{
	Map &map = env.getMap();
	MapNode n = map.getNode(p);
	const ContentFeatures &f = ndef.get(n);
	if (!f.toggles.empty()) {
		n.setContent(ndef.getId(f.toggles));
		if (f.away) {
			// faced as if they'd placed it, so it opens from them: turned only end for end, so a gate stays in its
			// fence's line (opened from the side, it keeps the way it faced)
			const u8 was = n.param2 & 0x03, facing = interact::facedirOf(intToFloat(p, BS) - eye);
			if (((facing - was) & 0x01) == 0)
				n.param2 = (u8)((n.param2 & ~0x03) | facing);
		}
		env.swapNode(p, n);
		return true;
	}
	if (f.swings == ContentFeatures::Swings::NO)
		return false;
	const std::optional<v3s16> other = partner(ndef, map, p);
	n.param2 = turned(n.param2, f.swings);
	env.swapNode(p, n);
	if (other) {
		MapNode o = map.getNode(*other);
		o.param2 = n.param2;
		env.swapNode(*other, o);
	}
	return true;
}

namespace {

v3f rightOf(u8 facing)
{
	static const v3f RIGHT[4] = { v3f(1, 0, 0), v3f(0, 0, -1), v3f(-1, 0, 0), v3f(0, 0, 1) };
	return RIGHT[facing & 0x03];
}

u8 turned(u8 param2, ContentFeatures::Swings swings)
{
	const bool open = param2 & DOOR_OPEN;
	const u8 by = (swings == ContentFeatures::Swings::LEFT) != open ? 1 : 3;
	return (u8)((param2 & ~(DOOR_OPEN | 0x03)) | (open ? 0 : DOOR_OPEN) | (((param2 & 0x03) + by) & 0x03));
}

} // namespace

} // namespace interact::doors
