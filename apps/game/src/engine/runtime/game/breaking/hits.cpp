// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/breaking/hits.h"

#include "src/server/server.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/platform/network/networkpacket.h"

namespace breaking {

void Hits::tell(const Hit &hit)
{
	if (hit.taken.empty())
		return;
	for (RemotePlayer *player : o.server->getEnv().getPlayers()) {
		const PlayerSAO *sao = player->getPlayerSAO();
		if (!sao || sao->getBasePosition().getDistanceFrom(hit.from * BS) > SEEN * BS)
			continue;
		NetworkPacket pkt(TOCLIENT_HIT, 0, player->getPeerId());
		wire::write(pkt, hit);
		o.server->Send(&pkt);
	}
}

} // namespace breaking
