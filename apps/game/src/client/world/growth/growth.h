// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/universe/worlds/sim/flora/plot/plot.h"
#include "src/engine/runtime/game/crops/crops.h"
#include <map>
#include <memory>
#include <vector>

class NodeDefManager;

namespace growth {

/*
	The quarter grid's plants as the client sees them grow (sprint 171): the
	crops table (shipped, as the server's), lent to the mesher, and when each
	mesh drawn with a crop in it is due to be drawn again, its next stage
	come. The calendar decides a stage, so nothing's sent as a crop grows:
	the mesh is made again when it turns.
*/
class Growth
{
public:
	// Once the node definitions are here: the table read and its sprites looked up. Throws std::invalid_argument.
	void boot(const NodeDefManager &ndef);
	// None before boot
	std::shared_ptr<const crops::Crops> crops() const { return m_crops; }

	// A mesh (its mesh position) is being made with these plots, now: when its next stage turns, it's due
	void meshing(v3s16 mesh, const std::vector<std::pair<v3s16, plot::Plot>> &plots, u32 now);
	// The meshes due now, let go of
	std::vector<v3s16> due(u32 now);

private:
	std::shared_ptr<const crops::Crops> m_crops;
	std::map<v3s16, u32> m_due; // by mesh position: when its soonest crop turns (game minutes)
};

} // namespace growth
