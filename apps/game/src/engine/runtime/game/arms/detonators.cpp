// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/arms/detonators.h"

#include "src/engine/runtime/game/people.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/game/arms/blasts.h"
#include "src/engine/runtime/game/arms/charges.h"
#include "src/engine/runtime/game/arms/table.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"

namespace arms {

void Detonators::press(PlayerSAO &who)
{
	ItemStack selected;
	const auto detonator = o.table.detonators.find(who.getWieldedItem(&selected).name);
	if (detonator == o.table.detonators.end())
		return;
	const std::string name = who.getPlayer()->getName();
	ServerEnvironment &env = (*o.world.env);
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
