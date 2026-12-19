// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/dig/turf.h"

namespace turf {

std::optional<MapNode> bared(Ground dug, Ground under)
{
	if (!dug.groups.count("turf") || !under.groups.count("loose") || under.groups.count("turf"))
		return std::nullopt;
	return MapNode(under.node.getContent(), dug.node.getParam1(), under.node.getParam2());
}

} // namespace turf
