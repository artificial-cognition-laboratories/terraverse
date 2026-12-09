// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/plants/riding.h"
#include <vector>

class ClientEnvironment;

namespace objects {

// The crowns the machines within `range` (BS) of `near` (BS) carry (sprint 152: felled trees falling), each where its
// foot node is in the scene now, as its machine is drawn.
std::vector<plants::Riding::Carried> crownsCarried(ClientEnvironment &env, v3f near, float range);

} // namespace objects
