// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "src/engine/runtime/state/map/block/mapnode.h"

namespace engine { struct World; }

/*
	Timber (2026-12-22): a tree of blocks (make/place/terra_tree.h) dug at its trunk comes down all at once. The logs
	over the one dug, joined to it (side by side, or a step up and across), and the leaves among them, go together:
	the logs fall as logs where it stood, the leaves as nothing. Only a tree: what's joined must hold leaves, so a
	wall of logs someone built stands when one's dug. A function of the map round where it's dug.
*/
namespace timber {

constexpr int MOST_LOGS = 64;  // a tree bigger than this isn't one (a log house with a hedge on it)
constexpr int LEAVES_REACH = 3; // blocks from a log that its leaves go with it

// The block `was` at `p` was just dug: if it was a tree's log, the rest of its tree comes down. How many logs did.
int fell(engine::World &world, v3s16 p, MapNode was);

} // namespace timber
