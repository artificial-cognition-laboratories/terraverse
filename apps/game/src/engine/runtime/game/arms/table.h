// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/arms/src/kinds.h"
#include "src/engine/runtime/state/map/block/mapnode.h"
#include <map>
#include <string>

/*
	The arms the mods declared (sprint 154): each item's as a gun, a grenade or a detonator, by its name,
	and each block that's a charge, by its content. Filled as their items and blocks are registered.
*/
namespace arms {

struct Table
{
	std::map<std::string, Gun> guns;
	std::map<std::string, Grenade> grenades;
	std::map<std::string, Detonator> detonators;
	std::map<std::string, Spout> spouts;
	std::map<content_t, double> charges; // J each goes off with
};

} // namespace arms
