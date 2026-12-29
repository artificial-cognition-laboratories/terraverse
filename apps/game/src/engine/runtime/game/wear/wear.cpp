// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/wear/wear.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/tool.h"
#include "src/engine/engine.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include <cmath>

namespace wear {

void by(engine::World &world, PlayerSAO &who, u32 amount)
{
	if (amount == 0 || world.people.creative(&who))
		return;
	ItemStack held;
	who.getWieldedItem(&held);
	const std::string what = held.getDescription(world.items.get());
	if (!held.addWear(amount, world.items.get()))
		return; // (the hand, or a thing that isn't a tool)
	who.setWieldedItem(held);
	if (!held.empty())
		return;
	const std::string name = who.getPlayer()->getName();
	actionstream << name << " wore out " << what << std::endl;
	world.people.notify(name, "Your " + what + " broke");
}

void use(engine::World &world, PlayerSAO &who, double share)
{
	ItemStack held;
	who.getWieldedItem(&held);
	by(world, who, (u32)std::ceil(wearOfUse(held, *world.items) * share));
}

bool dig(engine::World &world, PlayerSAO &who, const ItemGroupList &groups, double share)
{
	ItemStack selected, hand;
	const ItemStack tool = who.getWieldedItem(&selected, &hand);
	const DigParams dp = getDigParams(groups, &tool.getToolCapabilities(world.items.get(), &hand), tool.wear);
	if (!dp.diggable)
		return false;
	by(world, who, (u32)std::ceil(dp.wear * share));
	return true;
}

} // namespace wear
