// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/game/dig/carried.h"

#include "src/server/app/server.h"
#include "src/server/game/interact.h"
#include "src/server/players/player_sao.h"
#include "src/server/world/state/environment/serverenvironment.h"
#include "src/shared/game/dig/scoop.h"
#include "src/shared/game/objects/remoteplayer.h"
#include <sstream>

namespace dig {

void Carried::put(Server *server, PlayerSAO *who, const ItemStack &soil, int cells)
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
		interact::scatter(server->getEnv(), floatToInt(who->getBasePosition(), BS), { over });
	server->SendInventory(who->getPlayer(), false);
}

std::string Carried::keyOf(const ItemStack &soil)
{
	std::ostringstream key;
	soil.metadata.serialize(key);
	return key.str();
}

} // namespace dig
