// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/server/game/arms/blasts.h"
#include "src/server/game/arms/charges.h"
#include "src/server/game/arms/detonators.h"
#include "src/server/game/arms/effects.h"
#include "src/server/game/arms/guns.h"
#include "src/server/game/arms/requests.h"
#include "src/server/game/arms/shots.h"
#include "src/server/game/arms/spouts.h"
#include "src/server/game/arms/table.h"
#include "src/server/game/arms/throws.h"
#include <memory>
#include <string>

class Server;

/*
	Arms (sprint 154): guns, grenades, charges and detonators, as the mods declared them (Table), run by the
	engine: shots traced through the world, blasts released in it. The mod says what each is; this is what
	firing, throwing and setting one off does.
*/
namespace arms {

class Arms
{
public:
	struct Opts
	{
		Server *server;
		Table table;
		std::string world; // its folder: what's placed is kept there
		effects_played::Played *played = nullptr; // the mods' effects, a spout's drops play
	};
	// Every gun's round an item there is, every spout's matter a substance, and the charges placed in the world read; throws saying which isn't.
	static std::unique_ptr<Arms> boot(Opts o);

	const Table table;
	Effects effects;
	Shots shots;
	Charges charges;
	Blasts blasts;
	Guns guns;
	Throws throws;
	Detonators detonators;
	Spouts spouts;
	Requests requests;

private:
	Arms(Server *server, Table table, Charges::Opts charged, effects_played::Played *played);
};

} // namespace arms
