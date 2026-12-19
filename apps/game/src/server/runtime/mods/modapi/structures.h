// Builds as data (world.copy / world.paste, sprint 185): an area's blocks, as a palette of their names and
// each cell's place in it with its param2, so a mod can keep a map in its store and put it down again
// anywhere (an arena reset, a Holdout map). Blocks and their orientation; not their matter or entities.
#pragma once

#include "src/server/runtime/mods/sidecar/handlers.h"

class Server;

namespace modapi {

class Blocks;

class Structures {
public:
	struct Opts {
		Server &server;
		const Blocks &blocks;
	};
	explicit Structures(Opts o);

	sidecar::Entries calls();

private:
	Server &m_server;
	const Blocks &m_blocks;
};

} // namespace modapi
