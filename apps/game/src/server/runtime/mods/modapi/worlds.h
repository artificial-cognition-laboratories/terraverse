// The worlds mods read, each a body of the system: a place's time, where players land, and
// where the ground is.
#pragma once

#include "src/server/runtime/mods/sidecar/handlers.h"

class Server;
class WorldClock;

namespace modapi {

class Worlds {
public:
	struct Opts {
		Server &server;
		const WorldClock &clock;
	};
	explicit Worlds(Opts o);

	sidecar::Entries calls();

private:
	Server &m_server;
	const WorldClock &m_clock;
};

} // namespace modapi
