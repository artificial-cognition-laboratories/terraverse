// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/world/sim/water/parts.h"
#include <CMeshBuffer.h>
#include <optional>
#include <unordered_map>

class NodeDefManager;

namespace liquids {

class Snapshot;

// A node's liquid as the flat drawing has it
struct Shown
{
	float level, target; // of its open space; a full block's: its top, a node high (a river's top node: less)
	u8 r, g, b;
	bool sea = false;  // a full block of liquid (the sea, a river), not a fill
	bool held = false; // ... a river's or lake's: its top slopes through its corners
	// the sea's, looked at when its ground changes (not each time it's drawn):
	bool top = false;                // its top seen
	s8 from[4] = { -1, -1, -1, -1 }; // its sides: the sixteenth they stand from (−1: none)
};

/*
	A map block's flat liquid, as faces into its mesh: the sea's tops (alike
	ones in runs) and the sides where it stands over what's beside; a lake's
	top sloping through its corners (held::corners, as the grid's columns
	stand); a river's surface by column, at its field, over the open sixteenths
	under it (sprint 134); and fills, a top over the open sixteenths they stand in. What the
	grid draws, it leaves (Snapshot::owns).
*/
class Faces
{
public:
	struct Opts
	{
		const NodeDefManager &ndef;
	};
	explicit Faces(Opts o);

	struct Block
	{
		v3s16 blockpos;
		const std::unordered_map<u16, Shown> &nodes; // by keys::of
		scene::SMeshBuffer *mesh;                    // emptied: faces are added
		u32 daynight;
	};
	// From what's held of the map round it, on any thread (the flat water's)
	void build(const Block &b, Snapshot &map) const;

private:
	void sea(const Block &b, Snapshot &map) const;
	void lakeTop(const Block &b, Snapshot &map, v3s16 p, v3f o, const Shown &s, video::SColor colour, video::SColor top) const;
	void rivers(const Block &b, Snapshot &map) const;
	struct Over
	{
		v3s16 node;   // where it lies
		float eta;    // its surface, the map's sixteenths
		v3s16 water;  // its river's water there
	};
	std::optional<Over> riverOver(Snapshot &map, s16 x, s16 z) const;
	void fills(const Block &b, Snapshot &map) const;

	const NodeDefManager &m_ndef;
};

} // namespace liquids
