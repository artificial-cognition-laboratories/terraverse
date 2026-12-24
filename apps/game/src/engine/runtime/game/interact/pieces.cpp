// Terraverse: big pieces and mounting (sprint 201). See pieces.h.
#include "src/engine/runtime/game/interact/pieces.h"

#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/game/interact/doors.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/build/define/content/sunk.h"
#include <algorithm>

namespace interact::pieces {

namespace {
// Why `n` can't go against `under` from `above` (a mount refusing a floor), and its facing against a wall.
struct Mounted {
	std::optional<std::string> refused;
	std::optional<u8> facing;
};
Mounted mounted(const NodeDefManager &ndef, MapNode n, v3s16 under, v3s16 above);
// How far a block at p could sink onto what's under it (sixteenths, by quarters): the highest of that block's top.
s16 clearing(const NodeDefManager &ndef, Map &map, v3s16 p);
// The other blocks of the piece whose first block is at `at`, those still there as it put them.
std::vector<v3s16> rest(const NodeDefManager &ndef, Map &map, v3s16 at);
} // namespace

v3s16 turned(v3s16 o, u8 facing)
{
	// each quarter as rotateXZBy(−90): (x, z) → (z, −x), as 4dir turns a mesh
	for (u8 i = 0; i < (facing & 0x03); i++)
		o = v3s16(o.Z, o.Y, -o.X);
	return o;
}

Put put(const NodeDefManager &ndef, Map &map, MapNode n, const Where &where)
{
	const Mounted mount = mounted(ndef, n, where.under, where.above);
	if (mount.refused)
		return { .n = n, .refused = mount.refused };
	if (mount.facing)
		n.param2 = (u8)((n.param2 & ~0x03) | *mount.facing);
	n = seated(ndef, map, n, where.at);
	Put out{ .n = n };
	const ContentFeatures &f = ndef.get(n);
	for (const ContentFeatures::Piece &piece : f.pieces) {
		const v3s16 p = where.at + turned(piece.offset, n.param2 & 0x03);
		bool loaded;
		const MapNode there = map.getNode(p, &loaded);
		if (!loaded || !ndef.get(there).buildable_to)
			return { .n = n, .refused = std::string("There isn't room for it here") };
		out.rest.emplace_back(p, MapNode(ndef.getId(piece.name), n.param1, n.param2));
	}
	return out;
}

MapNode seated(const NodeDefManager &ndef, Map &map, MapNode n, v3s16 at)
{
	const ContentFeatures &f = ndef.get(n);
	if (!sunk::sinks(f) || f.mount != ContentFeatures::Mount::ANY)
		return n;
	// it sinks no further than its shallowest footing allows: its own block's, and its piece's others level with it
	s16 depth = clearing(ndef, map, at);
	for (const ContentFeatures::Piece &piece : f.pieces)
		if (piece.offset.Y == 0)
			depth = std::min(depth, clearing(ndef, map, at + turned(piece.offset, n.param2 & 0x03)));
	n.param2 = sunk::with(n.param2, depth);
	return n;
}

v3s16 first(const NodeDefManager &ndef, Map &map, v3s16 p)
{
	const MapNode n = map.getNode(p);
	const ContentFeatures &f = ndef.get(n);
	if (f.piece_of.empty())
		return p;
	const v3s16 at = p - turned(f.piece_at, n.param2 & 0x03);
	// (set apart by something else, a mod's world.set: it's a block of its own)
	return ndef.get(map.getNode(at)).name == f.piece_of ? at : p;
}

Whole whole(const NodeDefManager &ndef, Map &map, v3s16 p)
{
	Whole out{ .first = first(ndef, map, p) };
	if (const std::optional<v3s16> half = doors::partner(ndef, map, p))
		out.others.push_back(*half);
	if (out.first != p)
		out.others.push_back(out.first);
	for (const v3s16 o : rest(ndef, map, out.first))
		if (o != p)
			out.others.push_back(o);
	return out;
}

namespace {

std::vector<v3s16> rest(const NodeDefManager &ndef, Map &map, v3s16 at)
{
	const MapNode n = map.getNode(at);
	std::vector<v3s16> out;
	for (const ContentFeatures::Piece &piece : ndef.get(n).pieces) {
		const v3s16 p = at + turned(piece.offset, n.param2 & 0x03);
		if (ndef.get(map.getNode(p)).name == piece.name)
			out.push_back(p);
	}
	return out;
}

Mounted mounted(const NodeDefManager &ndef, MapNode n, v3s16 under, v3s16 above)
{
	const ContentFeatures &f = ndef.get(n);
	const v3s16 d = under - above;
	if (f.mount == ContentFeatures::Mount::CEILING && d.Y <= 0)
		return { .refused = std::string("It hangs under a ceiling") };
	if (f.mount != ContentFeatures::Mount::WALL)
		return {};
	if (d.Y != 0)
		return { .refused = std::string("It goes against a wall") };
	// its back (+z as placed facing 0) against the wall: the facing that turns +z toward it
	static const v3s16 BACK[4] = { v3s16(0, 0, 1), v3s16(1, 0, 0), v3s16(0, 0, -1), v3s16(-1, 0, 0) };
	for (u8 facing = 0; facing < 4; facing++)
		if (BACK[facing] == d)
			return { .facing = facing };
	return { .refused = std::string("It goes against a wall") };
}

} // namespace

namespace {
s16 clearing(const NodeDefManager &ndef, Map &map, v3s16 p)
{
	const v3s16 below = p - v3s16(0, 1, 0);
	bool loaded;
	const MapNode under = map.getNode(below, &loaded);
	if (!loaded || ndef.get(under).buildable_to)
		return 0; // nothing under it to sink onto
	// the top of what's under it: a cut block's highest sixteenth filled, smoothed ground's highest column, or whole
	int top = shape::STEPS;
	if (const shape::Shape *s = map.getShape(below)) {
		top = 0;
		for (int y = shape::STEPS - 1; y >= 0 && !top; y--)
			for (int z = 0; z < shape::STEPS && !top; z++)
				if (s->row(y, z))
					top = y + 1;
	} else if (const std::optional<ground::Top> t = map.groundTop(below)) {
		top = 0;
		for (const auto &column : t->cells)
			for (const u8 h : column)
				top = std::max<int>(top, h);
	}
	return std::min<s16>((s16)((shape::STEPS - top) / sunk::STEP * sunk::STEP), sunk::MOST);
}
} // namespace

} // namespace interact::pieces
