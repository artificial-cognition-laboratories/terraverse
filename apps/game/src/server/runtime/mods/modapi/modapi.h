// The mod API's engine half: what TypeScript mods may ask of the server, one leaf per noun,
// and the events they hear (sprint 185). The sidecar (server/app/mods/sidecar) carries the
// frames; this answers them. Everything here runs on the server thread, inside a window,
// with the environment locked.
#pragma once

#include "src/server/runtime/mods/sidecar/handlers.h"
#include "src/server/runtime/mods/sidecar/outbox.h"
#include "src/server/runtime/mods/modapi/blocks.h"
#include "src/server/runtime/mods/modapi/bodies.h"
#include "src/server/runtime/mods/modapi/cameras.h"
#include "src/server/runtime/mods/modapi/catalogue.h"
#include "src/server/runtime/mods/modapi/game.h"
#include "src/server/runtime/mods/modapi/matter.h"
#include "src/server/runtime/mods/modapi/players.h"
#include "src/server/runtime/mods/modapi/deaths.h"
#include "src/server/runtime/mods/modapi/spells.h"
#include "src/server/runtime/mods/modapi/effects.h"
#include "src/server/runtime/mods/modapi/stats.h"
#include "src/server/runtime/mods/modapi/worn.h"
#include "src/server/runtime/mods/modapi/drinks.h"
#include "src/server/runtime/mods/modapi/prompts.h"
#include "src/server/runtime/mods/modapi/structures.h"
#include "src/server/runtime/mods/modapi/ui.h"
#include "src/server/runtime/mods/modapi/keys.h"
#include "src/server/runtime/mods/modapi/panels.h"
#include "src/server/runtime/mods/modapi/store.h"
#include "src/server/runtime/mods/modapi/time.h"
#include "src/server/runtime/mods/modapi/worlds.h"
#include "src/server/runtime/clock/clock.h"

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
	Spells spells;
	Effects effects;
	Stats stats;
	Worn worn;
	Drinks drinks;
	Cameras cameras;
	sidecar::Handlers handlers;  // every leaf's calls

	// A run of the mods starting: what the last one showed is gone.
	void fresh();
};

} // namespace modapi
