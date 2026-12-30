// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/game/people.h"
#include "src/engine/runtime/game/arms/blasts.h"
#include "src/engine/runtime/game/arms/bullets.h"
#include "src/engine/runtime/game/arms/bursts.h"
#include "src/engine/runtime/game/arms/charges.h"
#include "src/engine/runtime/game/arms/detonators.h"
#include "src/engine/runtime/game/arms/effects.h"
#include "src/engine/runtime/game/arms/guns.h"
#include "src/engine/runtime/game/arms/requests.h"
#include "src/engine/runtime/game/arms/shots.h"
#include "src/engine/runtime/game/arms/spouts.h"
#include "src/engine/runtime/game/arms/table.h"
#include "src/engine/runtime/game/arms/throws.h"
#include <memory>
#include <string>

namespace engine { struct World; }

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
		engine::World &world;
		Table table;
		effects_played::Played *played = nullptr; // the mods' effects, a spout's drops play
	};
	// Every gun's round an item there is, every spout's matter a substance, and the charges placed in the world read; throws saying which isn't.
	static std::unique_ptr<Arms> boot(Opts o);

	const Table table;
	Effects effects;
	Shots shots;
	Charges charges;
	Blasts blasts;
	Bursts bursts;
	Bullets bullets;
	Guns guns;
	Throws throws;
	Detonators detonators;
	Spouts spouts;
	Requests requests;

private:
	Arms(engine::World &world, Table table, Charges::Opts charged, effects_played::Played *played);
};

} // namespace arms
