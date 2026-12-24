// What's drunk (sprint 196): an item whose definition says `drink` (kept as its group "drink"), right-clicked in the
// hand, is drunk: one taken from the stack and mods told who drank what (players.on("drink")), for its effect is
// theirs. Asked by the packet handler at a right-click.
#pragma once

#include "src/server/runtime/mods/sidecar/outbox.h"

class PlayerSAO;
class Server;

namespace modapi {

class Drinks {
public:
	struct Opts {
		Server &server;
		sidecar::Outbox &outbox;
	};
	explicit Drinks(Opts o);

	// A right-click with what's in their hand: drunk if it's a drink, and true; false if it isn't.
	bool drunk(PlayerSAO &who);

private:
	Server &m_server;
	sidecar::Outbox &m_outbox;
};

} // namespace modapi
