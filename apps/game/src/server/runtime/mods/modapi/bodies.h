// The creatures mods make and drive (world.bodies): spawned of a species, bred with genes of their own,
// sent after someone or somewhere (native pathing and gait do the going), hurt, removed, and what's
// heard of them: hurt, dead, a block broken in their way. Each is held by its object's id.
#pragma once

#include "src/server/runtime/mods/sidecar/handlers.h"
#include "src/server/runtime/mods/sidecar/outbox.h"
#include "src/engine/runtime/game/creatures/creatures.h"

class Server;
class EntitySAO;

namespace modapi {

class Blocks;

class Bodies {
public:
	struct Opts {
		Server &server;
		sidecar::Outbox &outbox;
		const Blocks &blocks;  // which world a place is on
	};
	explicit Bodies(Opts o);

	sidecar::Entries calls();
	// The mods started again: what they said of creatures (wild) is unsaid.
	void reset();

	// What the creatures tell (creatures::Heard): handed to them as they boot with the mods' species.
	creatures::Heard heard();

private:
	// A creature by id, or null (gone, or not a creature).
	EntitySAO *creature(s64 id) const;
	// The name of the player an object is, or "" (not a player, or none).
	std::string playerOf(u16 id) const;

	Server &m_server;
	sidecar::Outbox &m_outbox;
	const Blocks &m_blocks;
};

} // namespace modapi
