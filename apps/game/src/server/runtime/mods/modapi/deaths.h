// Who's dead, and what their death screen says (sprint 186): the page shows it (the "death" key) while they're
// dead, with Respawn, or held by a mod (game.players.respawning(false)) with the mod's reason, till it revives them.
#pragma once

#include "src/server/runtime/mods/sidecar/handlers.h"
#include <string>

class PlayerSAO;
class RemotePlayer;
class Server;
struct PlayerHPChangeReason;

namespace modapi {

class Deaths {
public:
	struct Opts {
		Server &server;
	};
	explicit Deaths(Opts o);

	sidecar::Entries calls();

	// Their health changed (Server::HandlePlayerHPChange): dead, their screen shown; up again, taken away.
	void health(PlayerSAO &who, s32 was, const PlayerHPChangeReason &why);
	// One come back who left dead: their death screen again (it had only been shown as they fell, and a
	// player saved dead joined to nothing they could respawn from).
	void joined(PlayerSAO &who);
	// Whether a dead player may respawn when they choose: not while a mod holds them.
	bool mayRespawn() const { return m_held.empty(); }
	// The mods started again: none holds the dead.
	void reset() { m_held.clear(); }

private:
	// Their death screen up, killed `by` ("" for no one).
	void shown(RemotePlayer &player, const std::string &by);
	Server &m_server;
	std::string m_held; // why the dead wait, said on their screen; empty: they respawn when they choose
};

} // namespace modapi
