// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "src/engine/runtime/state/map/block/mapnode.h"
#include <optional>
#include <string>
#include <vector>

class Map;
class NodeDefManager;

/*
	Big pieces and mounting (sprint 201), as ContentFeatures declares them (pieces, piece_of, piece_at, mount; a mod's
	`size` and `mount`, terra cuts the shape into a block each).

	A big piece is its first block (the item, put where they aim) and its others, each at its offset turned by the
	piece's facing. It's placed whole or not at all, dug whole, and used as its first block (a wardrobe's top opens
	it). A block that mounts is put only against a wall, its back to it, or under a ceiling. Pure over the map: the
	caller sets and removes.
*/
namespace interact::pieces {

// `offset` (as placed facing 0) turned to a 4dir `facing`, as the block's mesh and box are.
v3s16 turned(v3s16 offset, u8 facing);

// Where a block's put: `at` (above, or under when that's buildable to), against `under` from `above`.
struct Where {
	v3s16 under;
	v3s16 above;
	v3s16 at;
};
// `n` put: turned to its wall if it mounts on one, and the piece's other blocks with it, each place and its node; or
// why it can't go there (a mount refusing a floor, no room for the rest), as the player's told.
struct Put {
	MapNode n;
	std::vector<std::pair<v3s16, MapNode>> rest;
	std::optional<std::string> refused;
};
[[nodiscard]] Put put(const NodeDefManager &ndef, Map &map, MapNode n, const Where &where);

// `n`, a block drawn from a shape, sunk onto the ground under `at` and its piece's others on the same level, as far
// as the highest of it clears, by quarters (sprint 202, sunk.h): so it sits on ground cut lower than its block's
// floor. One that mounts on a wall or a ceiling isn't. The same on the server that puts it (put) and the client
// that shows it at once.
MapNode seated(const NodeDefManager &ndef, Map &map, MapNode n, v3s16 at);

// The first block of the piece p is in: p itself, unless it's one of a piece's others.
v3s16 first(const NodeDefManager &ndef, Map &map, v3s16 p);

// Everything that goes with the block at p when it's dug: its piece's first block, and the others (the piece's other
// blocks still there as it put them, a door's other half), p not among them.
struct Whole {
	v3s16 first;
	std::vector<v3s16> others;
};
Whole whole(const NodeDefManager &ndef, Map &map, v3s16 p);

} // namespace interact::pieces
