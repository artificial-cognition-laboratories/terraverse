// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <set>
#include <string>

class PlayerSAO;
class RemotePlayer;
class Server;

/*
	A player's mode (sprint 171): creative or survival, each player's own,
	switched by /creative and /survival; a player who's never switched plays
	the world's (creative_mode). Kept in their metadata.

	Creative is a set of permissions only it holds: flying, running fast,
	passing through walls, taking from the catalogue, digging at once. A
	player in survival holds none of them, whatever their role (an admin too:
	playing survival is playing it); their role decides only whether they may
	switch to creative in a world that isn't (builder and admin may).
*/
namespace mode {

enum class Mode { Survival, Creative };

Mode of(const PlayerSAO &sao);
// By name, for permissions (Server::getPlayerEffectivePrivs): the world's for a player not in it
Mode of(Server *server, const std::string &name);
inline bool creative(const PlayerSAO &sao) { return of(sao) == Mode::Creative; }

// Whether a permission is creative's
bool creatives(const std::string &permission);
// Their permissions as their mode has them: creative's added in creative, taken away in survival
void permissions(Mode mode, std::set<std::string> &privs);

// May they switch to creative? (a creative world, or a role that may build in one)
bool mayCreate(Server *server, const std::string &name);
// Switched: kept, their permissions sent, and what the mode decides told them (bars, the catalogue, being hurt)
void set(Server *server, PlayerSAO &sao, Mode mode);
// What a player's mode decides, told them as they join (set's, unswitched)
void apply(Server *server, PlayerSAO &sao);

} // namespace mode
