// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/state/objects/player.h"
#include <json/json.h>

class LocalPlayer;

namespace headless::truth {

/*
	What's so, that the mind isn't told (axon.body/1's truth; sprint 209): where the body really is and how it's moving,
	and what its legs were pressing, whether the mind or a skill pressed it. For the record beside a session, stamped as
	the readings it goes with are: what a skill did is what a mind that learns from raw senses is taught by.
*/
// Its components, as the contract has them; and their values now, in the same order.
Json::Value components();
Json::Value values(const LocalPlayer &player, const PlayerControl &pressed, float yaw, float pitch);

} // namespace headless::truth
