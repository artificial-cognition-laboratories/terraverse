// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/game/arms/detonators.h"

#include "src/server/app/server.h"
#include "src/server/game/arms/blasts.h"
#include "src/server/game/arms/charges.h"
#include "src/server/game/arms/table.h"
#include "src/server/players/player_sao.h"
#include "src/server/world/state/environment/serverenvironment.h"
#include "src/shared/game/items/inventory.h"
#include "src/shared/game/objects/remoteplayer.h"

namespace arms {

void Detonators::press(PlayerSAO &who)
{
	ItemStack selected;
	const auto detonator = o.table.detonators.find(who.getWieldedItem(&selected).name);
	if (detonator == o.table.detonators.end())
		return;
	const std::string name = who.getPlayer()->getName();
	ServerEnvironment &env = o.server->getEnv();
	const std::vector<v3s16> placed = o.charges.of(name, who.getBasePosition() / BS, detonator->second.range);
	actionstream << name << " sets off " << placed.size() << " charges" << std::endl;
	for (const v3s16 p : placed) {
		o.charges.forget(p);
		const auto charge = o.table.charges.find(env.getMap().getNode(p).getContent());
		if (charge == o.table.charges.end())
			continue; // (gone: dug, or set off by another's blast)
		env.removeNode(p);
		o.blasts.release(v3f::from(p), charge->second);
	}
}

} // namespace arms
