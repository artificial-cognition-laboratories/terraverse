// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/game/people.h"

class Server;

namespace game {

// The world's people as this server answers for them: its network, its players' privileges, its mods.
engine::People people(Server &server);

} // namespace game
