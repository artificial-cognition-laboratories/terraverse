// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <string>

class Server;
class PlayerSAO;

/*
	Stations as the page sees them (sprint 200): the server's side of engine/runtime/game/stations. What a player
	has open is the UI value `station` ({ kind: "crafting" | "storage", at, slots? } or null); the page opens the inventory on it, as
	a bench's, and says `station.close` when it's shut. Server thread.
*/
namespace players::stations {

// `sao` used the block at `at`: opened, and the page told, if it's a station. Whether it was one.
bool use(Server &server, PlayerSAO *sao, v3s16 at);
// A page's event: `station.close` closes theirs. Whether it was one of these.
bool heard(Server &server, PlayerSAO *sao, const std::string &name);
// Who's walked away from theirs: closed, and told.
void step(Server &server);

} // namespace players::stations
