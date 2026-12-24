// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Cuts (cuts.h): what placing (placing.cpp) and carving (carving.cpp) share.

#include "src/engine/runtime/game/cut/cuts.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"

namespace cut {

void Cuts::refuse(engine::World &world, PlayerSAO *who, const std::string &why)
{
	world.people.notify(who->getPlayer()->getName(), why);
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
