// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/arms/arms.h"

#include "src/server/server.h"
#include "src/engine/runtime/sim/rules/matter.h"
#include "src/engine/runtime/game/effects/played.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/build/define/items/itemdef.h"

namespace arms {

std::unique_ptr<Arms> Arms::boot(Opts o)
{
	const IItemDefManager *idef = o.server->idef();
	for (const auto &[item, gun] : o.table.guns)
		if (!idef->isKnown(gun.round))
			throw BaseException("arms: " + item + " is loaded with " + gun.round + ", which isn't an item");
	for (const auto &[item, spout] : o.table.spouts)
		if (!Spouts::made(serverMatter(o.server->world()).table, spout.matter))
			throw BaseException("arms: " + item + " pours " + spout.matter + ", which isn't a substance or a rock (assets/matter)");
	for (const auto &[item, spout] : o.table.spouts)
		if (spout.effect && (!o.played || !o.played->has(*spout.effect)))
			throw BaseException("arms: " + item + "'s drops play " + *spout.effect + ", which no mod declared (content.effects)");
	const std::string file = o.world + DIR_DELIM "charges.json";
	Charges::Opts charged{ file, Charges::read(file) };
	return std::unique_ptr<Arms>(new Arms(o.server, std::move(o.table), std::move(charged), o.played));
}

Arms::Arms(Server *server, Table t, Charges::Opts charged, effects_played::Played *played) :
	table(std::move(t)),
	effects({ /*server*/ server }),
	shots({ /*server*/ server, /*effects*/ effects }),
	charges(std::move(charged)),
	blasts({ /*server*/ server, /*table*/ table, /*charges*/ charges, /*effects*/ effects }),
	guns({ /*server*/ server, /*table*/ table, /*shots*/ shots, /*effects*/ effects }),
	throws({ /*server*/ server, /*table*/ table, /*blasts*/ blasts, /*shots*/ shots }),
	detonators({ /*server*/ server, /*table*/ table, /*charges*/ charges, /*blasts*/ blasts }),
	spouts({ .server = server, .table = table, .played = played }),
	requests({ .guns = guns, .throws = throws, .detonators = detonators, .spouts = spouts })
{}

} // namespace arms
