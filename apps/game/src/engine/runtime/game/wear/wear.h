// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include "src/engine/build/define/items/itemgroup.h"

class PlayerSAO;
namespace engine { struct World; }

/*
	What a tool's worn by (sprint 204): everything done with one ends here, whatever the work, so it wears and breaks
	alike and whoever held it is told. Nothing's worn in creative. How long one lasts is its material's (gear.h: uses),
	carried in its capabilities.
*/
namespace wear {

// The held tool worn by `amount` (of 65536, a tool's whole life); broken, it's gone from the hand.
void by(engine::World &world, PlayerSAO &who, u32 amount);
// By `share` of one use of it: a swing, a stroke, or a part of one (a sixteenth of a block off a whole).
void use(engine::World &world, PlayerSAO &who, double share = 1);
// What's worn in a slot (of worn::SLOTS), by `share` of a blow it's made to stand.
void worn(engine::World &world, PlayerSAO &who, size_t slot, double share);
// By digging `share` of a block of `groups`; what it is as hard as it is. None if what's held can't dig it.
[[nodiscard]] bool dig(engine::World &world, PlayerSAO &who, const ItemGroupList &groups, double share = 1);

} // namespace wear
