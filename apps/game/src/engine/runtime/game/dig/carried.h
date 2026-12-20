// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/build/define/items/inventory.h"
#include <map>
#include <string>

class PlayerSAO;
namespace engine { struct World; }

/*
	The soil a player carries, counted to the sixteenth (sprint 124: the shovel):
	what's dug goes in, a whole scoop (engine/runtime/game/dig/scoop.h) to their
	inventory for every one's worth, the rest kept here short of one, so no
	sixteenth dug is lost to rounding.
*/
namespace dig {

class Carried
{
public:
	// `cells` sixteenths of the soil `soil` (a scoop, its metadata the soil) dug by them.
	void put(engine::World &world, PlayerSAO *who, const ItemStack &soil, int cells);

private:
	static std::string keyOf(const ItemStack &soil);
	// player → soil (a scoop's metadata) → sixteenths kept short of a whole scoop
	std::map<std::string, std::map<std::string, std::pair<ItemStack, int>>> m_kept;
};

} // namespace dig
