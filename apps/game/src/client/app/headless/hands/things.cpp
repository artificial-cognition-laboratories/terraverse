// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/hands/things.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/client/world/session/ui_values.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/inventorymanager.h"
#include "src/engine/build/define/items/worn.h"

namespace headless {

namespace {

// A list there can be: what a mind calls it, the inventory's own name for it, and whether it's an open station's.
struct Row
{
	const char *name, *list;
	bool stations;
};
constexpr Row ROWS[] = {
	{ "main", "main", false },
	{ "craft", "craft", false },
	{ "made", "craftresult", false },
	{ "worn", worn::LIST, false },
	{ "store", "store", true },
	{ "fire_in", "fire_in", true },
	{ "fuel", "fuel", true },
	{ "fire_out", "fire_out", true },
	{ "ground", "", false },
};
static_assert(sizeof(ROWS) / sizeof(ROWS[0]) == size_t(Things::List::COUNT), "a row for every list");

const Row &rowOf(Things::List list) { return ROWS[size_t(list)]; }

InventoryLocation ours()
{
	InventoryLocation loc;
	loc.setCurrentPlayer();
	return loc;
}

} // namespace

const char *Things::nameOf(List list) { return rowOf(list).name; }

std::optional<InventoryLocation> Things::where(List list) const
{
	if (!rowOf(list).stations)
		return ours();
	const std::optional<Station> open = station();
	if (!open)
		return std::nullopt;
	InventoryLocation loc;
	loc.setNodeMeta(open->at);
	return loc;
}

const InventoryList *Things::list(List list) const
{
	const std::optional<InventoryLocation> at = where(list);
	const Inventory *inventory = at && list != List::GROUND ? m_client.getInventory(*at) : nullptr;
	return inventory ? inventory->getList(rowOf(list).list) : nullptr;
}

std::optional<std::string> Things::move(const Move &m)
{
	if (m.from == List::GROUND)
		return "what's on the ground is picked up, not moved";
	const InventoryList *from = list(m.from);
	if (!from)
		return std::string("there's no ") + nameOf(m.from) + " to take from: no station with one is open";
	if (m.from_slot < 0 || (u32)m.from_slot >= from->getSize())
		return std::string(nameOf(m.from)) + " has no slot " + std::to_string(m.from_slot);
	const ItemStack &thing = from->getItem(m.from_slot);
	// (what the grid would make isn't there till it's made: taking it makes it)
	if (thing.empty() && m.from != List::MADE)
		return std::string("there's nothing in ") + nameOf(m.from) + " " + std::to_string(m.from_slot);
	const u16 count = (u16)std::min<int>(m.count > 0 ? m.count : thing.count, 65535);
	if (m.from == List::MADE && thing.empty()) {
		craft(std::max(m.count, 1));
		return std::nullopt;
	}
	if (m.to == List::GROUND) {
		auto *drop = new IDropAction(); // (the client owns it from here)
		drop->count = count;
		drop->from_inv = *where(m.from);
		drop->from_list = rowOf(m.from).list;
		drop->from_i = (s16)m.from_slot;
		m_client.inventoryAction(drop);
		return std::nullopt;
	}
	const InventoryList *to = list(m.to);
	if (!to)
		return std::string("there's no ") + nameOf(m.to) + " to put it in: no station with one is open";
	if (m.to_slot >= (int)to->getSize())
		return std::string(nameOf(m.to)) + " has no slot " + std::to_string(m.to_slot);
	auto *move = new IMoveAction();
	move->count = count;
	move->from_inv = *where(m.from);
	move->from_list = rowOf(m.from).list;
	move->from_i = (s16)m.from_slot;
	move->to_inv = *where(m.to);
	move->to_list = rowOf(m.to).list;
	move->to_i = (s16)std::max(m.to_slot, -1);
	move->move_somewhere = m.to_slot < 0;
	m_client.inventoryAction(move);
	return std::nullopt;
}

void Things::craft(int count)
{
	auto *make = new ICraftAction();
	make->count = (u16)count;
	make->craft_inv = ours();
	m_client.inventoryAction(make);
	// (in order on one connection: made by the time it's taken)
	auto *take = new IMoveAction();
	take->count = 65535; // all there is
	take->from_inv = ours();
	take->from_list = rowOf(List::MADE).list;
	take->from_i = 0;
	take->to_inv = ours();
	take->to_list = rowOf(List::MAIN).list;
	take->move_somewhere = true;
	m_client.inventoryAction(take);
}

std::optional<std::string> Things::hold(int slot)
{
	if (slot < 0 || slot >= hotbar())
		return "only the first " + std::to_string(hotbar()) + " slots can be held";
	m_client.setPlayerItem((u16)slot);
	return std::nullopt;
}

std::optional<std::string> Things::wield(int slot)
{
	return slot < hotbar() ? hold(slot) : move({ .from = List::MAIN, .to = List::MAIN, .from_slot = slot, .to_slot = held() });
}

int Things::held() const { return m_client.getEnv().getLocalPlayer()->getWieldIndex(); }
int Things::hotbar() const { return m_client.getEnv().getLocalPlayer()->getMaxHotbarItemcount(); }

int Things::count(const std::string &item) const
{
	const InventoryList *main = list(List::MAIN);
	int n = 0;
	for (u32 i = 0; main && i < main->getSize(); i++)
		if (main->getItem(i).name == item)
			n += main->getItem(i).count;
	return n;
}

int Things::slotOf(const std::string &item) const
{
	const InventoryList *main = list(List::MAIN);
	for (u32 i = 0; main && i < main->getSize(); i++)
		if (main->getItem(i).name == item)
			return (int)i;
	return -1;
}

std::optional<Things::Station> Things::station() const
{
	const Json::Value &v = m_told.get("station");
	if (!v.isObject())
		return std::nullopt;
	return Station{ .kind = v["kind"].asString(), .at = v3s16(v["at"]["x"].asInt(), v["at"]["y"].asInt(), v["at"]["z"].asInt()),
		.burn = v["burn"].asFloat(), .fired = v["fired"].asFloat() };
}

void Things::shut() { m_client.sendUiEvent("station.close", "{}"); }

} // namespace headless
