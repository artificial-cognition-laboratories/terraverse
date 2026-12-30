// Terraverse: a node as a body meets it, and a map block of them.
#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <array>
#include <memory>

namespace navigate {

constexpr int STEPS = 16; // a node's sixteenths
constexpr int SPAN = 16;  // a chunk's nodes a side: a map block

// The four ways across, in a cell's order of sides.
constexpr int WAYS[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
constexpr int opposite(int way) { return way ^ 1; }

/*
	What one node is to a body: what's solid at its middle, `from`..`top` sixteenths over its base (top 0: open; over 16,
	it stands into the node above, as natural ground and a fence do), and how high it stands at the middle of each side,
	where a body comes in: a slope is a different height each, a stair's back is a wall, and a door is nothing at its
	middle and a wall along one side.
*/
struct Cell
{
	enum : u16 {
		KNOWN = 1,   // seen (or felt); without it, the rest means nothing
		CLIMB = 2,   // a ladder, a vine
		WATER = 4,   // a liquid that doesn't hurt
		HARM = 8,    // it hurts to be in or on: lava, fire, thorns
		DOOR = 16,   // used, it's out of the way
		OPAQUE = 32, // what's behind it can't be seen
		STEEP = 64,  // its top's a slope a body slides off, all of it
		SLOPE = 128, // its top's a slope (natural ground), not a step
		EDGE = 256,  // the end of this ground: past it is another grid of the planet, which can't be seen from here
	};
	u16 what = 0; // the caller's id for it
	u16 is = 0;
	u8 from = 0, top = 0;
	std::array<u8, 4> sides{};
	u8 steep = 0; // a bit a side: from there to its middle's too steep to walk up

	bool known() const { return is & KNOWN; }
	bool has(u16 flag) const { return is & flag; }
	bool steepBy(int side) const { return steep & (1 << side); }
	bool operator==(const Cell &) const = default;
};

// A map block's cells. Flat, x then y then z.
struct Chunk
{
	std::array<Cell, SPAN * SPAN * SPAN> cells{};
	static constexpr int index(int x, int y, int z) { return (z * SPAN + y) * SPAN + x; }
};

inline v3s16 chunkOf(v3s16 p) { return v3s16(p.X >> 4, p.Y >> 4, p.Z >> 4); }
inline int indexIn(v3s16 p) { return Chunk::index(p.X & 15, p.Y & 15, p.Z & 15); }
// The node a place (nodes, whole numbers at nodes' middles) is in.
inline v3s16 nodeOf(const v3f &at) { return v3s16(std::floor(at.X + 0.5f), std::floor(at.Y + 0.5f), std::floor(at.Z + 0.5f)); }

} // namespace navigate
