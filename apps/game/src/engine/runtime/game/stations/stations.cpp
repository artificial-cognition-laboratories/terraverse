// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/stations/stations.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/game/firing/firing.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/build/define/content/nodemetadata.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"

namespace stations {

namespace {
// What's at `at`, as a station: none if it isn't one.
std::optional<Stations::Open> stationAt(engine::World &world, v3s16 at);
// Whether `player` is near enough to `at` to use it.
bool near(PlayerSAO *player, v3s16 at);
// The store at `at`'s slots, made if it hasn't any yet: `slots` of them, or an oven's three lists (0).
void made(engine::World &world, v3s16 at, u16 slots);
} // namespace

bool Stations::use(engine::World &world, PlayerSAO *player, v3s16 at)
{
	const std::optional<Open> station = stationAt(world, at);
	if (!station)
		return false;
	if (!near(player, at))
		return true;
	close(world, player); // (one at a time)
	if (station->kind != Kind::CRAFTING)
		made(world, at, station->slots);
	m_open[player->getPlayer()->getName()] = *station;
	return true;
}

std::optional<Stations::Open> Stations::open(const std::string &player) const
{
	const auto it = m_open.find(player);
	return it == m_open.end() ? std::nullopt : std::optional<Open>(it->second);
}

void Stations::close(engine::World &world, PlayerSAO *player)
{
	const auto it = m_open.find(player->getPlayer()->getName());
	if (it == m_open.end())
		return;
	const Kind kind = it->second.kind;
	m_open.erase(it);
	if (kind != Kind::CRAFTING)
		return;
	Inventory *inv = player->getInventory();
	InventoryList *grid = inv->getList("craft");
	InventoryList *main = inv->getList("main");
	if (!grid || !main)
		return;
	for (u32 i = 0; i < grid->getSize(); i++) {
		ItemStack left = main->addItem(grid->takeItem(i, grid->getItem(i).count));
		interact::drop(world, player, left);
	}
	player->getPlayer()->setModified(true);
}

bool Stations::takes(const std::string &player, s32 index) const
{
	const bool corner = index >= 0 && index % GRID < 2 && index / GRID < 2;
	const auto it = m_open.find(player);
	return corner || (it != m_open.end() && it->second.kind == Kind::CRAFTING);
}

bool Stations::reaches(const std::string &player, v3s16 at) const
{
	const auto it = m_open.find(player);
	return it != m_open.end() && it->second.kind != Kind::CRAFTING && it->second.at == at;
}

bool Stations::told(const std::string &player, u8 burn, u8 fired)
{
	const auto it = m_open.find(player);
	const u16 shown = (u16)(burn << 8 | fired);
	if (it == m_open.end() || it->second.shown == shown)
		return false;
	it->second.shown = shown;
	return true;
}

std::vector<std::string> Stations::step(engine::World &world)
{
	std::vector<std::string> closed;
	for (auto it = m_open.begin(); it != m_open.end();) {
		RemotePlayer *p = world.env->getPlayer(it->first);
		PlayerSAO *sao = p ? p->getPlayerSAO() : nullptr;
		if (!sao) {
			it = m_open.erase(it); // gone: their grid stays as it was, saved with them
			continue;
		}
		const std::string name = it->first;
		const v3s16 at = it->second.at;
		++it;
		if (!stationAt(world, at) || !near(sao, at)) {
			close(world, sao);
			closed.push_back(name);
		}
	}
	return closed;
}

std::vector<ItemStack> Stations::emptied(Map &map, v3s16 p)
{
	std::vector<ItemStack> out;
	NodeMetadata *meta = map.getNodeMetadata(p);
	if (!meta)
		return out;
	for (InventoryList *list : meta->getInventory()->getLists()) // a store's one, an oven's three
		for (u32 i = 0; i < list->getSize(); i++)
			if (!list->getItem(i).empty())
				out.push_back(list->takeItem(i, list->getItem(i).count));
	return out;
}

namespace {

std::optional<Stations::Open> stationAt(engine::World &world, v3s16 at)
{
	const ContentFeatures &f = world.nodes->get(world.env->getMap().getNode(at));
	if (f.storage > 0)
		return Stations::Open{ .at = at, .kind = Stations::Kind::STORAGE, .slots = f.storage };
	if (f.station == ContentFeatures::Station::CRAFTING)
		return Stations::Open{ .at = at, .kind = Stations::Kind::CRAFTING };
	if (f.station == ContentFeatures::Station::KILN || f.station == ContentFeatures::Station::FURNACE)
		return Stations::Open{ .at = at, .kind = f.station == ContentFeatures::Station::KILN ? Stations::Kind::KILN : Stations::Kind::FURNACE };
	return std::nullopt;
}

bool near(PlayerSAO *player, v3s16 at)
{
	const v3f eye = player->getBasePosition() / BS + v3f(0, 1.6f, 0);
	return eye.getDistanceFrom(intToFloat(at, 1.f)) <= Stations::REACH;
}

void made(engine::World &world, v3s16 at, u16 slots)
{
	Map &map = world.env->getMap();
	NodeMetadata *meta = map.getNodeMetadata(at);
	if (!meta) {
		meta = new NodeMetadata(world.items.get());
		if (!map.setNodeMetadata(at, meta)) { // (Luanti's map takes it, or it's ours to free)
			delete meta;
			return;
		}
	}
	Inventory *inv = meta->getInventory();
	if (slots == 0) { // an oven's
		if (inv->getList(firing::Firing::LISTS[0]))
			return;
		for (const char *list : firing::Firing::LISTS)
			inv->addList(list, 1)->setWidth(1);
	} else if (InventoryList *list = inv->getList("store"); list && list->getSize() == slots) {
		return;
	} else {
		inv->addList("store", slots)->setWidth(Stations::ACROSS);
	}
	// (told to whoever has the block: Luanti sends a node's metadata when it changes)
	MapEditEvent event;
	event.type = MEET_BLOCK_NODE_METADATA_CHANGED;
	event.setPositionModified(at);
	map.dispatchEvent(event);
}

} // namespace

} // namespace stations
