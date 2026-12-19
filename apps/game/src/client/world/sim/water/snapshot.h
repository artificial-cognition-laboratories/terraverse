// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/world/sim/water/region.h"
#include "src/engine/runtime/sim/ground/ground.h"
#include "library/universe/form/shape/shape.h"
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

	MapNode getNode(v3s16 p) const { return m_region.getNode(p); }
	const fill::Fill *getFill(v3s16 p) const { return m_region.getFill(p); }
	const shape::Shape *getShape(v3s16 p) const { return m_region.getShape(p); }
	const NodeDefManager *getNodeDefManager() const { return m_region.getNodeDefManager(); }
	std::optional<ground::Top> groundTop(v3s16 p) { return m_region.groundTop(p); }
	// As Map::solidShape: cut, or smoothed ground (none: whole, or open)
	const std::optional<shape::Shape> &solidShape(v3s16 p) { return m_region.solidShape(p); }
	// Whether the grid draws p's liquid (only the block's nodes and those beside them are known)
	bool owns(v3s16 p) const { return m_owned.count(p) > 0; }
	HeldWater held() const { return m_region.held(/*wait*/ true); } // (the flat water's thread)
	// All but its blocks let go of, on the thread done with it (Region::shed)
	void shed()
	{
		m_region.shed();
		std::unordered_set<v3s16>().swap(m_owned);
	}

private:
	Region m_region; // the blocks round it
	std::unordered_set<v3s16> m_owned;
};

} // namespace liquids
