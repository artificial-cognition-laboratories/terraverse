// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"

class PlayerSAO;
struct ItemStack;
namespace engine { struct World; }

/*
	A plant's fruit picked (sprint 178): one of its bunches (flora::Graph::fruits) off a bush or a tree's crown, into the
	picker's hands. What it gives is Harvest's (a fruit each, berries by the handful); which are gone is kept in the
	plant's foot node (picked::KEY), so every client draws it without them and breaking it gives only the rest.
	The server's word: the client asks (TOSERVER_PICK), nothing's predicted.
*/
namespace pick {

// `who` picks fruit `fruit` of the plant standing at `foot`, into their hands. Throws std::invalid_argument saying why
// not: no plant there, no such fruit, already picked, out of reach.
void pick(engine::World &world, PlayerSAO &who, v3s16 foot, u16 fruit);

// The fruit taken off the plant by an eye at `eye` (BS), kept as picked, and what it gives; refused as pick() is.
ItemStack taken(engine::World &world, v3s16 foot, u16 fruit, v3f eye);

} // namespace pick
