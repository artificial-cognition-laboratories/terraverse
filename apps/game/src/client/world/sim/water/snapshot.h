// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/world/blocks/around.h"
#include "src/client/world/sim/water/surface.h"
#include "src/server/world/run/ground/ground.h"
#include "library/geometry/shape/shape.h"
#include <optional>
#include <unordered_map>
#include <unordered_set>

class ClientMap;
class NodeDefManager;
namespace planet { class Atlas; }

namespace liquids {

class Grid;
struct Shown;

/*
	What a block's flat water is built from, held for its thread (sprint 133:
	a block's build ran to 26 ms on the main thread): the blocks round it
	(blocks::Around), the rivers near, and which of its nodes and theirs the grid
	draws. Taken on the main thread while the grid's idle; read on the flat
	water's, as the map would be (the names are the map's, so ShapesDownOf reads
	it). A node's solid shape and a column's ground surface are each worked out
	once and kept: asked of the map, a smoothed one was worked out again for every
	node beside and over it.
*/
class Snapshot
{
public:
	struct Opts
	{
		ClientMap &map;
		const Grid &grid;
		const HeldWater &held;
		v3s16 blockpos;
		const std::unordered_map<u16, Shown> &nodes; // the block's, by keys::of: whose ownership's looked at
	};
	explicit Snapshot(Opts o);

	MapNode getNode(v3s16 p) const { return m_around.node(p); }
	const fill::Fill *getFill(v3s16 p) const { return m_around.fill(p); }
	const shape::Shape *getShape(v3s16 p) const { return m_around.shape(p); }
	const NodeDefManager *getNodeDefManager() const { return m_ndef; }
	std::optional<ground::Top> groundTop(v3s16 p);
	// As Map::solidShape: cut, or smoothed ground (none: whole, or open)
	const std::optional<shape::Shape> &solidShape(v3s16 p);
	// Whether the grid draws p's liquid (only the block's nodes and those beside them are known)
	bool owns(v3s16 p) const { return m_owned.count(p) > 0; }
	HeldWater held() const { return { &m_rivers, m_surface, m_rises, /*wait*/ true }; } // (the flat water's thread)

private:
	const NodeDefManager *m_ndef;
	const planet::Atlas *m_atlas;
	blocks::Around m_around;
	Rivers m_rivers;
	const RiverSurface *m_surface;
	RiverRises m_rises;
	std::unordered_set<v3s16> m_owned;
	std::unordered_map<v3s16, std::optional<ground::Top>> m_surfaces; // a column's top, by its top node
	std::unordered_map<v3s16, std::optional<shape::Shape>> m_solid;
};

} // namespace liquids
