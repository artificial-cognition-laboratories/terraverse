// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/dig/carried.h"

#include "src/engine/engine.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/game/dig/scoop.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include <sstream>

namespace dig {

void Carried::put(engine::World &world, PlayerSAO *who, const ItemStack &soil, int cells)
{
	auto &[stack, kept] = m_kept[who->getPlayer()->getName()][keyOf(soil)];
	stack = soil;
	kept += cells;
	ItemStack scoops = soil;
	scoops.count = (u16)(kept / scoop::CELLS);
	kept %= scoop::CELLS;
	if (scoops.count == 0)
		return;
	InventoryList *main = who->getInventory()->getList("main");
	const ItemStack over = main ? main->addItem(scoops) : scoops;
	if (!over.empty())
		interact::scatter(*world.env, floatToInt(who->getBasePosition(), BS), { over });
	world.people.inventory(who->getPlayer(), false);
}

std::string Carried::keyOf(const ItemStack &soil)
{
	std::ostringstream key;
	soil.metadata.serialize(key);
	return key.str();
}

} // namespace dig
