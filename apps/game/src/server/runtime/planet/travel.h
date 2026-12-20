// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <optional>
#include <string>
#include <utility>

class RemotePlayer;
class Server;

// Travel between a planet's bodies as the player sees it: the travel screen on the page while the land
// is made and they're set down. Where they go, and holding them, is the engine's
// (engine/runtime/state/terra.h's terraTravel and terraStepPlanet).
namespace travel {

// Send a player to a body: "" when they're on the way, else why not.
std::string to(Server &server, RemotePlayer *player, const std::string &body,
		std::optional<std::pair<double, double>> near);
// Each step: the travelling are landed and let go, the arrived told to drop the screen.
void step(Server &server, float dtime);
// Where one new to a body lands: the home's spawn (static_spawnpoint if it's set), another's
// landing. None if it has no land.
std::optional<v3s16> spawnOf(Server &server, int body);

} // namespace travel
