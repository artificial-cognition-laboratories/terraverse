// Spells as mods see them (sprint 195): each cast a player makes, heard as it goes off, and a spell locked for one
// player with a reason, refused them with it shown. The casting is the engine's (engine/runtime/game/magic); what a
// cast costs (mana, a silence) is a mod's policy, kept with these two.
#pragma once

#include "src/engine/runtime/game/magic/magic.h"
#include "src/server/runtime/mods/sidecar/handlers.h"
#include "src/server/runtime/mods/sidecar/outbox.h"

class Server;

namespace modapi {

class Ui;

class Spells {
public:
	struct Opts {
		Server &server;
		sidecar::Outbox &outbox;
		Ui &ui;
	};
	explicit Spells(Opts o);

	sidecar::Entries calls();
	// What magic tells (magic::Heard): handed to it as it boots with the mods' spells.
	magic::Heard heard();

private:
	Server &m_server;
	sidecar::Outbox &m_outbox;
	Ui &m_ui;
};

} // namespace modapi
