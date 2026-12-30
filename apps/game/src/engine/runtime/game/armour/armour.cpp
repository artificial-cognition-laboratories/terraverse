// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/armour/armour.h"

#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/worn.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/game/wear/wear.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"

namespace armour {

namespace {

// Where a shot struck (PlayerHPChangeReason.part), and which pieces are there: in worn::SLOTS' order, all of it 1
struct Struck
{
	const char *part;
	gear::PerSlot at;
};
constexpr Struck PARTS[] = {
	{ "head", { 1, 0, 0, 0, 0 } },
	{ "body", { 0, 0.8f, 0, 0, 0.2f } },
	{ "legs", { 0, 0, 0.75f, 0.25f, 0 } },
};
constexpr gear::Harm BLUNT{ 0, 0, 1 }; // a blow that doesn't say

const gear::PerSlot &landing(const std::string &part);
// What's worn in a slot, if it's armour.
const gear::Armour *piece(const engine::World &world, PlayerSAO &who, size_t slot);
// The share of a blow of these kinds that a piece stops.
float stopped(const gear::Armour &piece, const gear::Harm &by);

} // namespace

float through(engine::World &world, PlayerSAO &who, float harm, const PlayerHPChangeReason &why)
{
	const gear::Harm &by = why.by.total() > 0 ? why.by : BLUNT;
	const gear::PerSlot &at = landing(why.part);
	float past = 1;
	for (size_t slot = 0; slot < at.size(); slot++) {
		const gear::Armour *p = at[slot] > 0 ? piece(world, who, slot) : nullptr;
		if (!p)
			continue;
		past -= at[slot] * stopped(*p, by);
		wear::worn(world, who, slot, at[slot]);
	}
	return harm * past;
}

float pace(const engine::World &world, PlayerSAO &who)
{
	float kg = 0;
	for (size_t slot = 0; slot < worn::SLOTS.size(); slot++)
		if (const gear::Armour *p = piece(world, who, slot))
			kg += p->mass;
	return kg > 0 && !world.people.creative(&who) ? gear::pace(kg) : 1;
}

namespace {

const gear::PerSlot &landing(const std::string &part)
{
	for (const Struck &s : PARTS)
		if (part == s.part)
			return s.at;
	return gear::SHARES;
}

const gear::Armour *piece(const engine::World &world, PlayerSAO &who, size_t slot)
{
	const InventoryList *list = who.getInventory()->getList(worn::LIST);
	if (!list || slot >= list->getSize() || list->getItem(slot).empty())
		return nullptr;
	const std::optional<gear::Armour> &a = world.items->get(list->getItem(slot).name).armour;
	return a ? &*a : nullptr;
}

float stopped(const gear::Armour &piece, const gear::Harm &by)
{
	return (piece.stops.cut * by.cut + piece.stops.pierce * by.pierce + piece.stops.blunt * by.blunt) / by.total();
}

} // namespace

} // namespace armour
