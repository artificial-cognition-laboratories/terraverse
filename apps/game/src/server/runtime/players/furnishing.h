// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <string>

class Server;
class PlayerSAO;

/*
	What a player uses in their home, as the server runs it (sprint 201): its stations (players/stations: a bench, a
	chest) and its beds (players/beds), behind one door for the player's step and the page's events. Server thread.
*/
namespace players::furnishing {

// `sao` used the block at `at` (a big piece's first block): a station opened, a bed lain in. Whether it was one.
bool use(Server &server, PlayerSAO *sao, v3s16 at);
// A page's event for them (`station.close`). Whether it was one.
bool heard(Server &server, PlayerSAO *sao, const std::string &name);
// Who's walked away from theirs; everyone asleep: morning.
void step(Server &server);

} // namespace players::furnishing
