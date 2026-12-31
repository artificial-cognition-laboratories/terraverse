// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/dig/timed.h"
#include "src/client/world/session/client.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemgroup.h"

namespace dig {

Timed timed(Client &client, const MapNode &node, const ItemStack &selected, const ItemStack &hand)
{
	IItemDefManager *items = client.getItemDefManager();
	const ItemGroupList &groups = client.ndef()->get(node).groups;
	const ItemStack &tool = selected.name.empty() ? hand : selected;
	DigParams params = getDigParams(groups, &tool.getToolCapabilities(items, &hand), tool.wear);
	if (!params.diggable)
		params = getDigParams(groups, &hand.getToolCapabilities(items));
	const bool sweeps = params.diggable && params.time == 0;
	if (client.checkPrivilege("core:creative"))
		for (const char *group : { "crumbly", "choppy", "cracky", "snappy", "oddly_breakable_by_hand", "dig_immediate" })
			if (itemgroup_get(groups, group) > 0) {
				params.diggable = true;
				params.time = 0;
				break;
			}
	return { .params = params, .sweeps = sweeps };
}

} // namespace dig
