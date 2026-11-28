// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/figure/catalogue.h"
#include <memory>

// The figure's moves, read from the game's motion.json (bun bake:motion writes it): the one library a client's
// figures, the menu's and the wiki's all play. In a source checkout, the night's candidates beside them
// (bun sweep:motion), to look at in the debugger's Body tab. Throws figure::CatalogueError, naming the file and
// what's wrong.
std::unique_ptr<figure::Library> loadMotion();
// Where the choices of which variant each role plays are kept (scripts/bake/motion/picks.json): only a source
// checkout's game has one to write, so elsewhere "".
std::string motionPicksPath();
