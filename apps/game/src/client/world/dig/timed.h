// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/build/define/items/tool.h"

class Client;
struct ItemStack;
struct MapNode;

namespace dig {

struct Timed
{
	DigParams params;
	bool sweeps; // it breaks at once whatever the mode (grass, a flower): swept, one after another
};

/*
	How long the local player's dig of a block takes: with what's in the hand, or the bare hand where that can't; and in
	creative, whatever can be dug at all at once. The server times it the same way (handleCommand_Interact).
*/
Timed timed(Client &client, const MapNode &node, const ItemStack &selected, const ItemStack &hand);

} // namespace dig
