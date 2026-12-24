// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "src/engine/runtime/state/map/block/mapnode.h"
#include <optional>

class Map;
class NodeDefManager;
class ServerEnvironment;

/*
	Doors (sprint 199): a block that swings, and a block two tall, as ContentFeatures declares them (swings,
	mirror, upper, lower; a mod's `swings` and `height`, server/runtime/mods/mods.cpp makes the parts). And a
	block that turns into another used (sprint 201: toggles, high, away; terra makes the twins): a trapdoor flips
	up, a gate opens, each its open twin, keeping its facing (a gate's turned to open away from who opened it).

	A swinging block's box lies along one edge of its node, authored as it faces +z. Its param2 is 4dir: the low
	two bits its facing, DOOR_OPEN whether it's turned. Used, it turns a quarter about the end of its box it's
	hinged at, so its box moves to the edge beside, and back. A block two tall is two nodes, its lower (the item)
	and its upper, set, turned and broken together.
*/
namespace interact::doors {

constexpr u8 DOOR_OPEN = 0x04;

struct Placing {
	MapNode lower;                   // what goes where it's placed: the block, or its mirror
	std::optional<v3s16> upper_at;   // where its upper half goes, for a block two tall
	MapNode upper;                   // what goes there
};

// How a block's being put down: from `eye` looking along `look`; `high`, against the upper half of a face or under
// a ceiling.
struct Put {
	v3f eye;
	v3f look;
	bool high = false;
};

// The block `n` placed at `at`, its facing already set: as its mirror when they aim right of its middle, its high
// twin when it's put high, and with its upper half above it when it's two tall.
[[nodiscard]] Placing placing(const NodeDefManager &ndef, MapNode n, v3s16 at, const Put &put);

// p's other half, for a block two tall whose other half is there.
[[nodiscard]] std::optional<v3s16> partner(const NodeDefManager &ndef, Map &map, v3s16 p);

// p used by someone at `eye`: if it swings, it and its other half turn a quarter about its hinge; if it turns into
// another, it does. False if it does neither.
bool use(ServerEnvironment &env, const NodeDefManager &ndef, v3s16 p, v3f eye);

} // namespace interact::doors
