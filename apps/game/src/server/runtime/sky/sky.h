// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

class Server;

// Each player's sky (server/runtime/sky/sky.cpp): the real sun where they stand, and on a world
// that isn't a planet, the air's blue thinning to black as they climb.
void terraStepSkies(Server *server, float dtime);
