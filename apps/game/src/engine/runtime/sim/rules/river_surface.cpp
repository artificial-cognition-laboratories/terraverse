// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/sim/rules/river_surface.h"
#include "library/universe/matter/fill/fill.h"
#include "src/server/server.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/map/map.h"
#include <algorithm>
#include <cmath>

std::optional<int> terraHeldSurface(Server *server, v3s16 node)
{
	Map &map = server->getEnv().getMap();
	const MapNode n = map.getNode(node);
	if (n.getContent() == CONTENT_IGNORE || !(n.getParam2() & fill::HELD))
		return std::nullopt;
	const MapNode over = map.getNode(node + v3s16(0, 1, 0));
	if (over.getContent() == n.getContent() && (over.getParam2() & fill::HELD))
		return 16; // under its top: full
	const ServerTerra &t = server->terra();
	if (!(n.getParam2() & fill::LAKE)) {
		// a river's top: at its field (sprint 134); a cave's under its water table, full
		if (const rivers::Field *field = terraRiverField(server))
			if (const std::optional<float> surface = field->at(node.X, node.Z, terraRiseOf(server)))
				if (const std::optional<int> in = fill::surface::within(*surface, node.Y))
					return in;
		return 16;
	}
	// a lake's: its block's rise (the clients are sent it, terraSendRivers)
	const float rise = fill::surface::riseAt([&](v3s16 block) -> std::optional<float> {
		auto rb = t.river_blocks.find(block);
		return rb == t.river_blocks.end() || !rb->second.held || !rb->second.read_at ? std::nullopt
				: std::optional<float>(rb->second.rise);
	}, node);
	return std::clamp(16 + (int)std::lround(rise), 0, 16);
}
