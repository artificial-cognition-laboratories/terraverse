// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/world/sim/water/faces.h"
#include <unordered_map>

class NodeDefManager;

namespace liquids {

class Region;

// A block's liquid as the flat drawing shows it, worked out from what's held round it (Region), on any thread: the
// flat water's (sprint 138: a block of sea looked at on the main thread was up to 8 ms, dozens arriving at once)
namespace take {

struct Taken
{
	std::unordered_map<u16, Shown> nodes; // by keys::of
	bool gliding = false;                 // a level still closing on its fill
};

// Its fills (gliding from where `was` showed them), what's gone draining away, and the sea's (`ground`: looked at
// again, its nodes that can be seen; else kept as `was` had it)
Taken of(const NodeDefManager &ndef, Region &map, v3s16 blockpos, const std::unordered_map<u16, Shown> &was, bool ground);

} // namespace take

} // namespace liquids
