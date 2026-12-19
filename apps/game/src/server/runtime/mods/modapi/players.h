// The players mods hold, by name: who's here, telling them things, what they may do, where
// they are and putting them somewhere, their health (and what's heard of it), and what they carry.
#pragma once

#include "src/server/runtime/mods/sidecar/handlers.h"
#include "src/server/runtime/mods/sidecar/outbox.h"

class Server;
class RemotePlayer;
class PlayerSAO;
class InventoryList;
struct ItemStack;
struct PlayerHPChangeReason;

namespace modapi {

class Players {
public:
	struct Opts {
		Server &server;
		sidecar::Outbox &outbox;
	};
	explicit Players(Opts o);

	sidecar::Entries calls();

	// A player's health changed, from `was` (Server::HandlePlayerHPChange): mods hear it hurt, or dead.
	void health(PlayerSAO &who, s32 was, const PlayerHPChangeReason &why);

private:
	// A connected player by name, or null.
	RemotePlayer *find(const std::string &name) const;
	// Them in the world, or refused PLAYER_GONE.
	PlayerSAO &here(const std::string &name) const;
	// What they carry, or refused PLAYER_GONE.
	InventoryList &mainOf(const std::string &name) const;
	// So many of an item: refused ITEM_UNDECLARED, or ARGUMENT_INVALID for a count out of 1–65535.
	ItemStack stackOf(const std::string &item, s64 count) const;
	// What they carry, sent to them again.
	void sent(const std::string &name);

	Server &m_server;
	sidecar::Outbox &m_outbox;
};

} // namespace modapi
