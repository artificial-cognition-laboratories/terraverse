// game.announce and commands.set: what's said to everyone, and the commands mods add.
#pragma once

#include "src/server/runtime/mods/sidecar/handlers.h"

class Server;

namespace modapi {

class Game {
public:
	struct Opts {
		Server &server;
	};
	explicit Game(Opts o);

	sidecar::Entries calls();

private:
	Server &m_server;
};

} // namespace modapi
