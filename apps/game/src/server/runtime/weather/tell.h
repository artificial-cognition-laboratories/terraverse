// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

class Server;

namespace weathertell {

// Each player told the weather they stand in, for the page (set_ui "weather"): every few seconds, and at
// once for someone new. What it reads, and what weathers the blocks, is the engine's
// (engine/runtime/sim/rules/weather.cpp). Nothing of it is drawn.
void step(Server &server, float dtime);

} // namespace weathertell
