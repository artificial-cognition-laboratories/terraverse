// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/form/voxels/voxels.h"
#include "library/universe/matter/gear/gear.h"
#include <array>
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

class Inventory;

/*
	worn: what a body wears (sprint 196; hands, and drawn on the figure, sprint 205). Five slots, the "worn" list of
	a player's inventory, one item to each; and what an item is on the body: pieces, each drawn round one bone.

	A piece is drawn in its bone's own frame, in sixteenths of the body before it's scaled to a person's height (a
	chest is 8 × 8 × 4 of them, a limb 4 across): the bone's joint at 0, y up, z ahead. x is the viewer's right as
	they face the wearer, so for a bone there are two of, away from the body: a pair's drawn once, mirrored for the
	other side. The bones' sizes and where they stand: assets/misc/figure.json.
*/
namespace worn {

inline constexpr const char *LIST = "worn";
// In the list's order (an item's group "wear" is its slot's place, from 1).
inline constexpr std::array<const char *, 5> SLOTS = { "head", "chest", "legs", "feet", "hands" };

static_assert(SLOTS.size() == (size_t)gear::Slot::Count, "gear::Slot's are these, in this order");

using Names = std::array<std::string, SLOTS.size()>;
// What an inventory's worn list holds, by slot ("" for nothing, or for an inventory with no such list).
Names names(const Inventory &inventory);

// The bones a piece goes on, in the order they're sent; those from FIRST_PAIR on are two, a side each.
inline constexpr std::array<const char *, 8> BONES = { "head", "chest", "hips", "upper_arm", "forearm", "hand", "thigh", "shin" };
inline constexpr size_t FIRST_PAIR = 3;

struct Piece
{
	u8 bone = 0; // of BONES
	v3f at;      // its grid's corner, sixteenths in the bone's frame
	voxels::Voxels voxels;
	std::optional<u32> under; // 0xRRGGBB: its lining, what the body itself is there; what shows where a joint opens

	bool paired() const { return bone >= FIRST_PAIR; }
};
void serialize(std::ostream &os, const std::vector<Piece> &pieces);
std::vector<Piece> deSerialize(std::istream &is); // throws SerializationError, voxels::Error
// What it stops, if anything (its warmth isn't sent: no body feels it yet).
void serialize(std::ostream &os, const std::optional<gear::Armour> &armour);
std::optional<gear::Armour> armour(std::istream &is);

} // namespace worn
