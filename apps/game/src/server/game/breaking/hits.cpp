// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/game/breaking/hits.h"

#include "src/server/app/server.h"
#include "src/server/players/player_sao.h"
#include "src/server/world/state/environment/serverenvironment.h"
#include "src/shared/game/objects/remoteplayer.h"
#include "src/shared/platform/network/networkpacket.h"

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
