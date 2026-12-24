// Effects as mods play them (sprint 196): one of content.effects played at a place (smoke over a camp, a chest's
// burst of coin) or held by a body, going where it goes. A looping one plays till it's stopped; every one a run of
// the mods started is stopped when the mods start again.
#pragma once

#include "src/server/runtime/mods/sidecar/handlers.h"
#include <cstdint>
#include <set>

class Server;

namespace modapi {

class Blocks;

class Effects {
public:
	struct Opts {
		Server &server;
		Blocks &blocks;
	};
	explicit Effects(Opts o);

	sidecar::Entries calls();
	// A new run of the mods: what the last one left playing is stopped.
	void reset();

private:
	Server &m_server;
	Blocks &m_blocks;
	std::set<uint32_t> m_playing; // what's been played, for reset (an ended one stopped again is nothing)
};

} // namespace modapi
