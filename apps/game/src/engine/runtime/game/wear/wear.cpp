// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/wear/wear.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/tool.h"
#include "src/engine/build/define/items/worn.h"
#include "src/engine/engine.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include <cmath>

namespace wear {

namespace {
// Told, as it goes: what it was.
void broke(engine::World &world, PlayerSAO &who, const ItemStack &what);
} // namespace

void by(engine::World &world, PlayerSAO &who, u32 amount)
{
	if (amount == 0 || world.people.creative(&who))
		return;
	ItemStack held;
	who.getWieldedItem(&held);
	const ItemStack before = held;
	if (!held.addWear(amount, world.items.get()))
		return; // (the hand, or a thing that isn't a tool)
	who.setWieldedItem(held);
	if (held.empty())
		broke(world, who, before);
}

void worn(engine::World &world, PlayerSAO &who, size_t slot, double share)
{
	InventoryList *list = who.getInventory()->getList(::worn::LIST);
	if (!list || slot >= list->getSize() || world.people.creative(&who))
		return;
	ItemStack piece = list->getItem(slot);
	const ItemStack before = piece;
	if (!piece.addWear((u32)std::ceil(wearOfUse(piece, *world.items) * share), world.items.get()))
		return;
	list->changeItem(slot, piece);
	if (!piece.empty())
		return;
	broke(world, who, before);
	world.people.wore(&who);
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

namespace {

void broke(engine::World &world, PlayerSAO &who, const ItemStack &what)
{
	const std::string name = who.getPlayer()->getName(), called = what.getDescription(world.items.get());
	actionstream << name << " wore out " << called << std::endl;
	world.people.notify(name, "Your " + called + " broke");
}

} // namespace

} // namespace wear
