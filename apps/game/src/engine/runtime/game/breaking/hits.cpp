// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/breaking/hits.h"

#include "src/engine/engine.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"

namespace breaking {

void Hits::tell(const Hit &hit)
{
	if (hit.taken.empty())
		return;
	for (RemotePlayer *player : o.world.env->getPlayers()) {
		const PlayerSAO *sao = player->getPlayerSAO();
		if (!sao || sao->getBasePosition().getDistanceFrom(hit.from * BS) > SEEN * BS)
			continue;
		o.world.people.struck(player, hit);
	}
}

} // namespace breaking
