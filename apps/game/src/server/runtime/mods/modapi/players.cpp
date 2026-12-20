#include "src/server/runtime/mods/modapi/players.h"

#include "src/server/server.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/platform/util/text/string.h"
#include "src/server/runtime/mods/sidecar/msgpack.h"
#include "src/engine/runtime/game/creatures/creatures.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/inventory.h"
#include <cmath>

namespace modapi {

Players::Players(Opts o) :
	m_server(o.server),
	m_outbox(o.outbox)
{}

sidecar::Entries Players::calls()
{
	using sidecar::Args;
	using sidecar::Call;
	using sidecar::Refusal;
	namespace answers = sidecar::answers;
	return {
		// [name] → [hp, hp max]
		{ Call::PlayerHealth, [this](const Args &a) {
			PlayerSAO &p = here(a.string(0));
			const s64 hp = p.getHP(), max = p.accessObjectProperties()->hp_max;
			return [=](sidecar::mp::Writer &w) {
				w.array(2);
				w.integer(hp);
				w.integer(max);
			};
		} },
		// [name, amount (negative heals), by player ("" for none)]
		{ Call::PlayerHurt, [this](const Args &a) {
			PlayerSAO &p = here(a.string(0));
			RemotePlayer *by = a.string(2).empty() ? nullptr : find(a.string(2));
			PlayerHPChangeReason why(PlayerHPChangeReason::SET_HP);
			why.object = by ? by->getPlayerSAO() : nullptr;
			why.from_mod = true;
			p.setHP((s32)p.getHP() - (s32)std::lround(a.number(1)), why);
			return answers::none();
		} },
		// [name] → they stand again, at full health, where they are (one dead waits on the death screen till then)
		{ Call::PlayerRevive, [this](const Args &a) {
			PlayerSAO &p = here(a.string(0));
			p.setHP(p.accessObjectProperties()->hp_max, PlayerHPChangeReason(PlayerHPChangeReason::RESPAWN));
			return answers::none();
		} },
		// [name, item, count] → how many didn't fit (none given of an unknown item: ITEM_UNDECLARED)
		{ Call::PlayerGive, [this](const Args &a) {
			InventoryList &main = mainOf(a.string(0));
			const ItemStack over = main.addItem(stackOf(a.string(1), a.integer(2)));
			sent(a.string(0));
			return answers::number(over.count);
		} },
		// [name, item, count] → how many were taken (at most what they had)
		{ Call::PlayerTake, [this](const Args &a) {
			InventoryList &main = mainOf(a.string(0));
			const ItemStack taken = main.removeItem(stackOf(a.string(1), a.integer(2)), false);
			sent(a.string(0));
			return answers::number(taken.count);
		} },
		// [name, item] → how many they carry
		{ Call::PlayerCount, [this](const Args &a) {
			InventoryList &main = mainOf(a.string(0));
			stackOf(a.string(1), 1);
			s64 n = 0;
			for (u32 i = 0; i < main.getSize(); i++)
				if (main.getItem(i).name == a.string(1))
					n += main.getItem(i).count;
			return answers::number((double)n);
		} },
		// [name] → [item or "", count]: what's in their hand
		{ Call::PlayerHeld, [this](const Args &a) {
			ItemStack selected;
			here(a.string(0)).getWieldedItem(&selected);
			const std::string item = selected.name;
			const s64 count = selected.count;
			return [=](sidecar::mp::Writer &w) {
				w.array(2);
				w.string(item);
				w.integer(count);
			};
		} },
		{ Call::PlayersList, [this](const Args &) {
			std::vector<std::string> names;
			for (RemotePlayer *p : m_server.getEnv().getPlayers())
				if (p->getPeerId() != PEER_ID_INEXISTENT)
					names.push_back(p->getName());
			return answers::strings(std::move(names));
		} },
		{ Call::PlayerTell, [this](const Args &a) {
			if (find(a.string(0)))
				m_server.notifyPlayer(a.string(0).c_str(), utf8_to_wide(a.string(1)));
			return answers::none();
		} },
		// by their roles and grants (server/access): an admin may do anything
		{ Call::PlayerCan, [this](const Args &a) {
			return answers::boolean(m_server.checkPriv(a.string(0), a.string(1)));
		} },
		{ Call::PlayerKick, [this](const Args &a) {
			if (RemotePlayer *p = find(a.string(0)))
				m_server.DenyAccess(p->getPeerId(), SERVER_ACCESSDENIED_CUSTOM_STRING, a.string(1));
			return answers::none();
		} },
		{ Call::PlayerPosition, [this](const Args &a) {
			RemotePlayer *p = find(a.string(0));
			PlayerSAO *sao = p ? p->getPlayerSAO() : nullptr;
			return answers::vec(sao ? std::optional<v3f>(sao->getBasePosition() / BS) : std::nullopt);
		} },
		// held while the land there's made (engine/runtime/sim/rules/planet.cpp)
		{ Call::PlayerPlace, [this](const Args &a) {
			RemotePlayer *p = find(a.string(0));
			return answers::string(p ? terraPlace(m_server.world(), p, floatToInt(a.vec(1), 1)) : a.string(0) + " isn't here");
		} },
	};
}

void Players::health(PlayerSAO &who, s32 was, const PlayerHPChangeReason &why)
{
	const s32 hp = who.getHP();
	if (hp >= was)
		return;
	// who did it: a player by name, or a creature by its id
	std::string player;
	s64 body = 0;
	if (ServerActiveObject *by = why.object) {
		if (by->getType() == ACTIVEOBJECT_TYPE_PLAYER)
			player = static_cast<PlayerSAO *>(by)->getPlayer()->getName();
		else if (by->getType() == ACTIVEOBJECT_TYPE_LUAENTITY && creatures::speciesOf(*static_cast<EntitySAO *>(by)))
			body = by->getId();
	}
	const std::string name = who.getPlayer()->getName();
	m_outbox.post(sidecar::Event::PlayerHurt, 6, [&](sidecar::mp::Writer &w) {
		w.string(name);
		w.integer(hp);
		w.integer(was - hp);
		w.string(player);
		w.integer(body);
		w.string(why.part);
	});
	if (hp == 0)
		m_outbox.post(sidecar::Event::PlayerDied, 3, [&](sidecar::mp::Writer &w) {
			w.string(name);
			w.string(player);
			w.integer(body);
		});
}

PlayerSAO &Players::here(const std::string &name) const
{
	RemotePlayer *p = find(name);
	if (!p || !p->getPlayerSAO())
		throw sidecar::Refusal("PLAYER_GONE", name + " isn't here");
	return *p->getPlayerSAO();
}

InventoryList &Players::mainOf(const std::string &name) const
{
	Inventory *inv = here(name).getInventory();
	InventoryList *main = inv ? inv->getList("main") : nullptr;
	if (!main)
		throw sidecar::Refusal("PLAYER_GONE", name + " carries nothing");
	return *main;
}

ItemStack Players::stackOf(const std::string &item, s64 count) const
{
	if (!m_server.getItemDefManager()->isKnown(item))
		throw sidecar::Refusal("ITEM_UNDECLARED", "no mod declares an item " + item);
	if (count < 1 || count > 0xffff)
		throw sidecar::Refusal("ARGUMENT_INVALID", "a count is 1 to 65535");
	return ItemStack(item, (u16)count, 0, m_server.getItemDefManager());
}

void Players::sent(const std::string &name)
{
	if (RemotePlayer *p = find(name))
		m_server.SendInventory(p, false);
}

RemotePlayer *Players::find(const std::string &name) const
{
	RemotePlayer *p = m_server.getEnv().getPlayer(name);
	return p && p->getPeerId() != PEER_ID_INEXISTENT ? p : nullptr;
}

} // namespace modapi
