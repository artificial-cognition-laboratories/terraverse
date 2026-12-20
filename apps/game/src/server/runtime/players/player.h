// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <string>

class PlayerSAO;
class Server;
namespace Json { class Value; }

// A player's own: what they're given as they join, sprinting and the map each step, the page's events about
// them (true when handled: the catalogue, the map's Go there); what creative grants is mode.h's.
void terraJoinPlayer(Server *server, PlayerSAO *sao);
void terraStepPlayers(Server *server, float dtime);
bool terraUiEvent(Server *server, PlayerSAO *sao, const std::string &name, const Json::Value &payload);
