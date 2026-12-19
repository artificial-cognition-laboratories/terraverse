// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/world/blocks/around.h"
#include "src/client/world/sim/water/surface.h"
#include "src/engine/runtime/sim/ground/ground.h"
#include "library/universe/form/shape/shape.h"
#include <optional>
#include <unordered_map>

class ClientMap;
class NodeDefManager;
namespace planet { class Atlas; }

namespace liquids {

/*
	The map's blocks in a box, held for a water thread to read as the map
	would be (the names are the map's, so ShapesDownOf reads it): the blocks
	(blocks::Around), the rivers over them, the river surface and its rises.
	Taken on the main thread; read on one other. A node's solid shape and a
	column's ground top are each worked out once and kept. The flat water's
	Snapshot reads a block's (sprint 133), the grid's scan its columns' (138).
*/
class Region
{
public:
	struct Opts
	{
		ClientMap &map;
		const HeldWater &held;
		v3s16 low, high; // blocks, both held
	};
	explicit Region(Opts o);

	MapNode getNode(v3s16 p) const { return m_around.node(p); }
	const fill::Fill *getFill(v3s16 p) const { return m_around.fill(p); }
	const shape::Shape *getShape(v3s16 p) const { return m_around.shape(p); }
	const NodeDefManager *getNodeDefManager() const { return m_ndef; }
	std::optional<ground::Top> groundTop(v3s16 p);
	// As Map::solidShape: cut, or smoothed ground (none: whole, or open)
	const std::optional<shape::Shape> &solidShape(v3s16 p);
	// The rivers held: a worker's (`wait`: it may wait for a column's base; the scan's thread doesn't)
	HeldWater held(bool wait) const { return { &m_rivers, m_surface, m_rises, wait }; }
	// All but its blocks let go of, on the thread done with it (blocks::Around::shed): nothing's read after
	void shed();

private:
	const NodeDefManager *m_ndef;
	const planet::Atlas *m_atlas;
	blocks::Around m_around;
	Rivers m_rivers;
	const RiverSurface *m_surface;
	RiverRises m_rises;
	std::unordered_map<v3s16, std::optional<ground::Top>> m_surfaces; // a column's top, by its top node
	std::unordered_map<v3s16, std::optional<shape::Shape>> m_solid;
};

} // namespace liquids
