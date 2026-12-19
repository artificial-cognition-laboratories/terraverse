// The world's matter, climate and sound as mods reach them (world.matter, world.climate, world.sound, and
// content.substances): heat put into a block or a substance added to it, a block's temperature, the
// weather at a place, the substances there are, and a mod's sound played somewhere.
#pragma once

#include "src/server/runtime/mods/sidecar/handlers.h"

class Server;

namespace modapi {

class Blocks;

class Matter {
public:
	struct Opts {
		Server &server;
		const Blocks &blocks; // which world a place is on
	};
	explicit Matter(Opts o);

	sidecar::Entries calls();

private:
	Server &m_server;
	const Blocks &m_blocks;
};

} // namespace modapi
