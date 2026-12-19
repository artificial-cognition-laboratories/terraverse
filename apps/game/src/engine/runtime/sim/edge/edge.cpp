// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/sim/edge/edge.h"
#include "src/server/server.h"
#include "src/engine/build/make/mapgen_plane.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"

namespace edge {

namespace {
// nodes under the bedrock that are surely falling for good: a jump off the edge has a
// moment to be seen going, and nothing stands down there
constexpr s32 FALLEN = 64;
} // namespace

Edge::Edge(Opts o) : o(o) {}

std::unique_ptr<Edge> Edge::forWorld(Server &server, const MapgenParams &params)
{
	if (params.mgtype != MAPGEN_PLANE)
		return nullptr;
	const terragen::Plane plane = *terragen::WorldCode::decode(static_cast<const MapgenPlaneParams &>(params).code).plane;
	return std::make_unique<Edge>(Opts{ .server = server, .bottom = params.water_level - plane.depth() });
}

void Edge::step()
{
	for (RemotePlayer *player : o.server.getEnv().getPlayers()) {
		PlayerSAO *sao = player->getPlayerSAO();
		if (!sao || sao->isDead() || sao->getBasePosition().Y / BS > o.bottom - FALLEN)
			continue;
		if (sao->isImmortal())
			sao->respawn();
		else
			sao->setHP(0, PlayerHPChangeReason(PlayerHPChangeReason::FALL));
	}
}

} // namespace edge
