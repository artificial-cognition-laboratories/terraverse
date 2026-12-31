// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// What's happened to a body since its last step (sprint 210). Gathered once, and read by both levels of a sense, its
// numbers and its words, so the two can't tell it differently.
#pragma once

#include "library/platform/base/irr_v3d.h"
#include "src/engine/runtime/game/damage/suffered.h"
#include <optional>
#include <string>
#include <vector>

namespace headless {

// A sound that reached it.
struct Sound
{
	std::string name;      // its group's: "arms--sounds--pistol"
	std::optional<v3f> at; // nodes; none: in its own head
	float loud = 1;        // as played, before the distance
};

struct Happened
{
	std::vector<damage::Suffered> hurts;
	std::vector<Sound> sounds;
};

} // namespace headless
