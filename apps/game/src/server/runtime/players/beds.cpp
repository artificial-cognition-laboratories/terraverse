// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/runtime/players/beds.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/server/server.h"

namespace players::beds {

namespace {
constexpr u32 DUSK = 18500, DAWN = 5500, MORNING = 6000; // the day's thousandths of an hour
} // namespace

bool use(Server &server, PlayerSAO *sao, v3s16 at)
{
	const u32 now = server.getEnv().getTimeOfDay();
	const bool night = now >= DUSK || now < DAWN;
	if (!server.terra().beds.use(server.world(), sao, at, night))
		return false;
	const std::string name = sao->getPlayer()->getName();
	server.world().people.notify(name, night ? "You sleep. When everyone here's asleep, it's morning" :
			"Your bed's set: you'll wake here. You can only sleep at night");
	return true;
}

void step(Server &server)
{
	if (!server.terra().beds.step(server.world()))
		return;
	server.setTimeOfDay(MORNING);
	server.terra().beds.wake();
	for (RemotePlayer *p : server.getEnv().getPlayers())
		server.world().people.notify(p->getName(), "The night passes");
	actionstream << "everyone slept: morning" << std::endl;
}

} // namespace players::beds
