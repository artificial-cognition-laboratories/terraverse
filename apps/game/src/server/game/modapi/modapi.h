// The mod API's engine half: what TypeScript mods may ask of the server, one leaf per noun,
// and the events they hear (sprint 185). The sidecar (server/app/mods/sidecar) carries the
// frames; this answers them. Everything here runs on the server thread, inside a window,
// with the environment locked.
#pragma once

#include "src/server/app/mods/sidecar/handlers.h"
#include "src/server/app/mods/sidecar/outbox.h"
#include "src/server/game/modapi/blocks.h"
#include "src/server/game/modapi/bodies.h"
#include "src/server/game/modapi/catalogue.h"
#include "src/server/game/modapi/game.h"
#include "src/server/game/modapi/matter.h"
#include "src/server/game/modapi/players.h"
#include "src/server/game/modapi/deaths.h"
#include "src/server/game/modapi/prompts.h"
#include "src/server/game/modapi/structures.h"
#include "src/server/game/modapi/ui.h"
#include "src/server/game/modapi/keys.h"
#include "src/server/game/modapi/panels.h"
#include "src/server/game/modapi/store.h"
#include "src/server/game/modapi/time.h"
#include "src/server/game/modapi/worlds.h"
#include "src/server/world/clock.h"

class Server;

namespace modapi {

class ModApi {
public:
	struct Opts {
		Server &server;
		double &now;  // game time as mods see it: a skip moves it
	};
	explicit ModApi(Opts o);

	sidecar::Outbox outbox;
	WorldClock clock;
	Game game;
	Players players;
	Store store;
	Time time;
	Worlds worlds;
	Blocks blocks;
	Catalogue catalogue;
	Bodies bodies;
	Matter matter;
	Structures structures;
	Ui ui;
	Panels panels;
	Keys keys;
	Prompts prompts;
	Deaths deaths;
	sidecar::Handlers handlers;  // every leaf's calls

	// A run of the mods starting: what the last one showed is gone.
	void fresh();
};

} // namespace modapi
