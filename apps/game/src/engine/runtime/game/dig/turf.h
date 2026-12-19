// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/build/define/items/itemgroup.h"
#include "src/engine/runtime/state/map/block/mapnode.h"
#include <optional>

/*
	Turf (sprint 152): ground whose top is its own (grass over soil, the group `turf`). Dug into, what's
	left of it is the soil under it: its cut steps aren't its top, and drawn as it they striped a hole
	with a line of grass every sixteenth down. The server's dig and its client's prediction both ask it.
*/
namespace turf {

// A block and what's beneath it, each with its groups.
struct Ground
{
	MapNode node;
	const ItemGroupList &groups;
};
// What `dug` is once dug into, `under` beneath it: the soil under it (its kind, its fine earth), if it's turf
// over loose ground that isn't; none if it stays as it is.
std::optional<MapNode> bared(Ground dug, Ground under);

} // namespace turf
