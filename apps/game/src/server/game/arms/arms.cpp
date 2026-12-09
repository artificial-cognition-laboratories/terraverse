// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/game/arms/arms.h"

#include "src/server/app/server.h"
#include "src/shared/base/exceptions.h"
#include "src/shared/platform/system/filesys.h"
#include "src/shared/game/items/itemdef.h"

namespace arms {

std::unique_ptr<Arms> Arms::boot(Opts o)
{
	const IItemDefManager *idef = o.server->idef();
	for (const auto &[item, gun] : o.table.guns)
		if (!idef->isKnown(gun.round))
			throw BaseException("arms: " + item + " is loaded with " + gun.round + ", which isn't an item");
	const std::string file = o.world + DIR_DELIM "charges.json";
	Charges::Opts charged{ file, Charges::read(file) };
	return std::unique_ptr<Arms>(new Arms(o.server, std::move(o.table), std::move(charged)));
}

Arms::Arms(Server *server, Table t, Charges::Opts charged) :
	table(std::move(t)),
	effects({ /*server*/ server }),
	shots({ /*server*/ server, /*effects*/ effects }),
	charges(std::move(charged)),
	blasts({ /*server*/ server, /*table*/ table, /*charges*/ charges, /*effects*/ effects }),
	guns({ /*server*/ server, /*table*/ table, /*shots*/ shots, /*effects*/ effects }),
	throws({ /*server*/ server, /*table*/ table, /*blasts*/ blasts, /*shots*/ shots }),
	detonators({ /*server*/ server, /*table*/ table, /*charges*/ charges, /*blasts*/ blasts }),
	requests({ /*guns*/ guns, /*throws*/ throws, /*detonators*/ detonators })
{}

} // namespace arms
