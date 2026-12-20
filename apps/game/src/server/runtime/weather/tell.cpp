// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/runtime/weather/tell.h"
#include "src/server/server.h"
#include "src/engine/engine.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/build/make/mapgen.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "library/universe/space/system/system.h"
#include <json/json.h>
#include <unordered_set>

namespace weathertell {

namespace {

const float PERIOD = 2.0f; // s between telling each player

} // namespace

void step(Server &server, float dtime)
{
	if (!terraWorld(server.world()))
		return;
	ServerTerra &t = server.terra();
	t.weather_timer -= dtime;
	const bool look = t.weather_timer <= 0;
	if (look)
		t.weather_timer = PERIOD;
	const s16 sea = server.world().emerge->mgparams->water_level;
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "";
	std::unordered_set<std::string> here;
	for (RemotePlayer *player : server.world().env->getPlayers()) {
		PlayerSAO *sao = player->getPlayerSAO();
		if (!sao || player->getPeerId() == PEER_ID_INEXISTENT)
			continue;
		const std::string name = player->getName();
		here.insert(name);
		auto told = t.weather_told.find(name);
		if (!look && told != t.weather_told.end())
			continue; // someone new is told at once; the rest every PERIOD
		const v3f pos = sao->getBasePosition() / BS;
		std::optional<TerraWeather> w;
		// above the air, in space, there's no weather; none on seam, or while it settles
		if (pos.Y - sea < terragen::SPACE_BOUNDARY)
			w = terraWeather(server.world(), pos);
		Json::Value v; // null: no weather to show
		if (w) {
			const fluid::Sample &s = w->sample;
			v["temperature"] = s.temperature - 273.15;
			v["humidity"] = s.humidity;
			v["precipitation"] = s.precipitation;
			v["snow"] = s.snow;
			v["wind"]["x"] = s.wind_u;
			v["wind"]["z"] = s.wind_v;
			v["pressure"] = s.pressure / 100;
			// events go only when there are any
			for (int e = 0; e < (int)fluid::Event::Count; e++)
				if (s.events & (1u << e))
					v["events"].append(fluid::EVENT_NAMES[e]);
		}
		const std::string json = Json::writeString(writer, v);
		if (told != t.weather_told.end() && told->second == json)
			continue;
		server.setUi(player, "weather", json);
		t.weather_told[name] = json;
	}
	for (auto it = t.weather_told.begin(); it != t.weather_told.end();)
		it = here.count(it->first) ? std::next(it) : t.weather_told.erase(it);
}

} // namespace weathertell
