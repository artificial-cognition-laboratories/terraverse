// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Cuts (cuts.h): what placing (placing.cpp) and carving (carving.cpp) share.

#include "src/engine/runtime/game/cut/cuts.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"

namespace cut {

void Cuts::refuse(engine::World &world, PlayerSAO *who, const std::string &why)
{
	world.people.notify(who->getPlayer()->getName(), why);
}

void Cuts::resend(engine::World &world, const peel::Box &box)
{
	Map &map = world.env->getMap();
	for (const v3s16 &p : record::blocks(box)) {
		bool valid;
		const MapNode n = map.getNode(p, &valid);
		if (!valid)
			continue;
		// the node (kept as it is: a swap, so its metadata stays), then its shape after it
		for (const MapEditEventType type : { MEET_SWAPNODE, MEET_SHAPE }) {
			MapEditEvent event;
			event.type = type;
			event.p = p;
			event.n = n;
			event.setPositionModified(p);
			map.dispatchEvent(event);
		}
	}
}

void Cuts::give(engine::World &world, PlayerSAO *who, v3s16 at, const ItemStack &stack)
{
	InventoryList *main = who->getInventory()->getList("main");
	const ItemStack over = main ? main->addItem(stack) : stack;
	if (!over.empty())
		interact::scatter(*world.env, at, { over });
	world.people.inventory(who->getPlayer(), false);
}

} // namespace cut
