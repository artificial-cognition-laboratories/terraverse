// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/figure/catalogue.h"
#include <memory>

// The figure's moves, read from the game's motion store (assets/motion, staged into its share): the one library a
// client's figures, the menu's and the wiki's all play. Throws figure::CatalogueError, naming the file and what's
// wrong.
std::unique_ptr<figure::Library> loadMotion();
// The store the game read (its share's copy).
std::string motionStagedPath();
// The checkout's store (apps/game/assets/motion), which the Body tab discards from: only a source checkout's game
// has one, so elsewhere "".
std::string motionSourcePath();
