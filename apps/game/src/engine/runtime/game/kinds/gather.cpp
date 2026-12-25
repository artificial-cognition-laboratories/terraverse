// Terraverse: F held, what lies round the feet picked up (dropped.h).
#include "src/engine/runtime/game/kinds/dropped.h"

#include "library/platform/base/constants.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include <vector>

int dropped::gather(ServerEnvironment &env, PlayerSAO &who)
{
	if (who.isGone() || who.isDead())
		return 0;
	// from just above the feet, so what lies on the floor a step down or up is in reach too
	const v3f at = who.getBasePosition() + v3f(0, BS / 2, 0);
	std::vector<ServerActiveObject *> lying;
	env.getObjectsInsideRadius(lying, at, GATHER * BS, [](ServerActiveObject *obj) {
		auto *entity = dynamic_cast<EntitySAO *>(obj);
		return entity && !entity->isGone() && itemOf(*entity);
	});
	for (ServerActiveObject *obj : lying)
		obj->rightClick(&who);
	return (int)lying.size();
}
