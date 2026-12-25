// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/form/cut/cut.h"
#include <json/json.h>
#include <string>
#include <vector>

class PlayerSAO;
namespace engine { struct World; }
struct ItemStack;

/*
	Blocks by parts (sprint 192, 2026-12-22): a block held placed as a half- or quarter-metre cube of itself on that
	grid (Tab), remembered where it's placed (record.h) and dug back whole; and a cube of that size carved out of
	what's there, or of smoothed ground. The rules a place is judged by are blocks.h, the same on the client.
	(Sprint 123's members, the standard timbers a tool peeled off a log, were taken out 2026-12-24.)
*/
namespace cut {

class Cuts
{
public:
	// A block placed by parts where they aim ({ at: its lowest corner, world sixteenths; axes; part: 16, 8 or 4 }),
	// sent by their client in place of placing: a cube of the block held, written into the world at sixteenths.
	// Refused where it would overlap anything. TEMP(2026-12-22): it costs a whole block until an amount can be less.
	void place(engine::World &world, PlayerSAO *who, const Json::Value &payload);
	// A dig of the block at p: true if a block placed by parts was there, given back whole.
	bool dig(engine::World &world, PlayerSAO *who, v3s16 p);
	// A cube carved out of what's there ({ at: its lowest corner, world sixteenths; size: 4, 8 or 16, its corner on
	// that grid across and a quarter's up, where they stand: sprint 202 }), out of each block it's in, sent by their client in place of a dig where it digs by parts, or at smoothed ground
	// (carving.cpp, 2026-12-22): smoothed ground there cut as it lies first; a block wholly carved away is given as
	// its drops. TEMP(2026-12-22): any block, whatever's held, until digging by parts weighs tool × material.
	void carve(engine::World &world, PlayerSAO *who, const Json::Value &payload);

private:
	// Tells them why not, in their chat.
	static void refuse(engine::World &world, PlayerSAO *who, const std::string &why);
	// What's in the blocks `box` (world sixteenths) is in sent again as it is: a client that showed a change there at
	// once (placing and carving are predicted) sees it wasn't made.
	static void resend(engine::World &world, const peel::Box &box);
	// What a carve of `box` (world sixteenths) left without support taken out (crumble.h), its drops where a node's
	// wholly gone (crumbling.cpp). TEMP(2026-12-24): a node partly fallen gives nothing, until an amount can be less.
	static void crumble(engine::World &world, const peel::Box &box);
	// Into their inventory, or at their feet if it's full.
	static void give(engine::World &world, PlayerSAO *who, v3s16 at, const ItemStack &stack);
	static constexpr float REACH = 8; // nodes: how far from their eyes they carve and place
	// What's placed (record.h), kept in the blocks it's in (record::Placed, Map::getPlaced):
	// a placed block remembered; every one meeting `box` (world sixteenths) forgotten.
	static void remember(engine::World &world, const record::Member &member);
	static void forget(engine::World &world, const peel::Box &box);
	static std::vector<record::Member> members(engine::World &world, v3s16 p);
	static void keep(engine::World &world, v3s16 p, const std::vector<record::Member> &members);
	// A placed block taken out of every block it's in, and given back whole to whoever took it.
	void back(engine::World &world, PlayerSAO *who, v3s16 node, const record::Member &member);
};

} // namespace cut
