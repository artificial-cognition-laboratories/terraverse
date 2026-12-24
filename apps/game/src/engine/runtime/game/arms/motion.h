// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/arms/src/bloom.h"

class Player;

namespace arms {

// How a player's body is moving, as their gun's bloom reads it: the server's copy of them or the client's own
// (each has the speed and stance the client last moved them by).
bloom::Motion motionOf(const Player &player);

} // namespace arms
