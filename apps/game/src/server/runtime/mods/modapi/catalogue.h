// What the universe has, by name: every block and every item, the engine's and the mods'.
#pragma once

#include "src/server/runtime/mods/sidecar/handlers.h"

class Server;

namespace modapi {

class Catalogue {
public:
	struct Opts {
		Server &server;
	};
	explicit Catalogue(Opts o);

	// content.blocks → every block's name; content.items → every item's that isn't a block
	sidecar::Entries calls();

private:
	Server &m_server;
};

} // namespace modapi
