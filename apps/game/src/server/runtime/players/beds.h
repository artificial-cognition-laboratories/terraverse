// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"

class Server;
class PlayerSAO;

/*
	Beds as the server runs them (sprint 201): the server's side of engine/runtime/game/beds. Lain in, a bed's where
	its sleeper wakes after dying; at night they sleep, and when everyone here's asleep, it's morning. Server thread.
*/
namespace players::beds {

// `sao` lay in the bed at `at`: told what it did. Whether it was one.
bool use(Server &server, PlayerSAO *sao, v3s16 at);
// Everyone asleep: morning, and everyone told.
void step(Server &server);

} // namespace players::beds
