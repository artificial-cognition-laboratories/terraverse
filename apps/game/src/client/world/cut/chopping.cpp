// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/cut/chopping.h"
#include "src/client/world/cut/cutting_detail.h"
#include "src/client/world/player/figure.h"

#include "src/client/app/shell/host/ui.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/game/pointing/pointedthing.h"
#include "src/engine/runtime/state/map/map.h"
#include <algorithm>
#include <cstdlib>

namespace cut {

bool Chopping::take(const PointedThing &pointed) const
{
	if (!fells(pointed))
		return false;
	const v3s16 node = pointed.node_undersurface, face = pointed.node_abovesurface - node;
	if (std::abs(face.X) + std::abs(face.Y) + std::abs(face.Z) != 1)
		return false;
	// the sixteenth under the crosshair, kept in the node pointed at
	v3s16 cell = shape::hit(node, pointed.intersection_point, face).cell;
	cell = v3s16(std::clamp<s16>(cell.X, 0, shape::STEPS - 1), std::clamp<s16>(cell.Y, 0, shape::STEPS - 1),
			std::clamp<s16>(cell.Z, 0, shape::STEPS - 1));
	Json::Value payload;
	payload["node"] = detail::list(node);
	payload["face"] = detail::list(face);
	payload["aim"] = detail::list(cell);
	detail::send(m_opts.client, "fell.chop", payload);
	return true;
}

bool Chopping::landed(const Figure &figure, const PointedThing &pointed) const
{
	const std::optional<figure::Hit> &hit = figure.hit();
	return hit && hit->strike == figure::Strike::SWING && take(pointed);
}

bool Chopping::fells(const PointedThing &pointed) const
{
	if (pointed.type != POINTEDTHING_NODE)
		return false;
	LocalPlayer *player = m_opts.client->getEnv().getLocalPlayer();
	if (!player)
		return false;
	ItemStack selected, hand;
	const std::string &held = player->getWieldedItem(&selected, &hand).name;
	Map &map = m_opts.client->getEnv().getMap();
	// only a standing tree's: a log someone placed is dug, as any block is
	if (detail::built(map, pointed.node_undersurface))
		return false;
	const MapNode n = map.getNode(pointed.node_undersurface);
	const ItemGroupList &groups = m_opts.client->ndef()->get(n).groups;
	for (const Json::Value &g : m_opts.ui.get("fell")["tools"][held])
		if (g.isString() && groups.count(g.asString()))
			return true;
	return false;
}

} // namespace cut
