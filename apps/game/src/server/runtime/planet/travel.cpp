// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/state/world/spawn.h"
#include "src/server/runtime/planet/travel.h"
#include "src/server/server.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/state/terra.h"
#include <json/json.h>

namespace travel {

std::string to(Server &server, RemotePlayer *player, const std::string &body,
		std::optional<std::pair<double, double>> near)
{
	const std::string refused = terraTravel(server.world(), player, body, near);
	if (!refused.empty())
		return refused;
	Json::Value ui;
	ui["body"] = body;
	ui["name"] = terraBodyName(server.world(), terraBody(server.world(), body));
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "";
	server.setUi(player, "travel", Json::writeString(writer, ui));
	return "";
}

void step(Server &server, float dtime)
{
	for (RemotePlayer *player : terraStepPlanet(server.world(), dtime))
		server.setUi(player, "travel", "null");
}

std::optional<v3s16> spawnOf(Server &server, int body)
{
	if (body == planet::Atlas::HOME)
		return floatToInt(findSpawn(server.world()), BS);
	return terraLanding(server.world(), body, std::nullopt);
}

} // namespace travel
