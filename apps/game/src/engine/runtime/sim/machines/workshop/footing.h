// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/navigate/navigate.h"
#include "src/engine/runtime/sim/machines/workshop/ground_read.h"
#include <vector>

namespace workshop {

/*
	A map block as a body's way-finding has it (sprint 209, library/universe/entities/navigate): its cells, from the
	very boxes and solids the body's physics stands on, and what each node is (a door, a ladder, water, lava) from its
	definition. Read in two halves, as its ground is: taken on the map's thread (a copy), worked out anywhere.
*/
class Footing
{
public:
	// None: the block isn't loaded, or it holds a node not yet known.
	static std::optional<Footing> take(Map &map, v3s16 block);
	// `ndef` and `atlas` (none: not a planet) outlive the call; both are read only.
	navigate::Chunk cells(const NodeDefManager &ndef, const planet::Atlas *atlas) const;

private:
	Footing(GroundSnapshot ground, std::vector<MapNode> nodes, std::vector<int> filled) :
		m_ground(std::move(ground)), m_nodes(std::move(nodes)), m_filled(std::move(filled)) {}

	GroundSnapshot m_ground;
	std::vector<MapNode> m_nodes; // the block's own, as navigate::Chunk lays them
	std::vector<int> m_filled;    // which of them have water lying in them, to swim in
};

} // namespace workshop
