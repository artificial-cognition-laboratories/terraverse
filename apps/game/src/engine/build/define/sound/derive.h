// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/matter/matter/matter.h"
#include "library/render/sound/sound.h"
#include "src/engine/build/define/items/itemgroup.h"
#include <optional>

class NodeDefManager;

/*
	A block's sound facts, from what it's made of (sprint 163): how its matter's held (from its state and its
	groups: logs and leaves are both wood), its grain, density and hardness (from its substance, or its rock's
	minerals). Derived once on the server, after every block's matter is registered, and sent with the
	definitions: the client has no matter of its own (it's the server's, and a mod's blocks only the server knows).
*/
namespace sounds {

// Every registered block's (ContentFeatures::sound). Throws matter::MatterError for matter the table hasn't got.
void derive(NodeDefManager &ndef, const matter::Matter &table);

// One block's: none for one that can't be stood on or struck (air) and isn't a liquid, a plant or leaves, and for
// one with no matter that isn't a plant: it makes no sound.
std::optional<sound::Matter> of(const std::optional<MatterBlock> &block, const std::optional<MatterFamily> &family,
		const ItemGroupList &groups, bool walkable, const matter::Matter &table);

} // namespace sounds
