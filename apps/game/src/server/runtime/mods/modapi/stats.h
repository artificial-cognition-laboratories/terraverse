// A player's stats as mods set them (sprint 196): their most health, how fast they walk, and how much more or less
// each element they strike with or are struck by does (stats::Table, which the engine applies to every blow). A
// mod's sum of whatever it grants (a passive tree, armour, a potion), set whole each time it changes.
#pragma once

#include "src/server/runtime/mods/sidecar/handlers.h"

class Server;

namespace modapi {

class Stats {
public:
	struct Opts {
		Server &server;
	};
	explicit Stats(Opts o);

	sidecar::Entries calls();
	// A new run of the mods: every player's stats as the engine's own again, till the mods set them.
	void reset();

private:
	Server &m_server;
};

} // namespace modapi
