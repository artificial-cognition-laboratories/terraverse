// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/runtime/players/stations.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/server/server.h"
#include <json/json.h>

namespace players::stations {

namespace {
// The page's `station` value: what's open for them, or null; an oven's glow with it.
void tell(Server &server, RemotePlayer *player, firing::Firing::Glow glow = {});
// The oven `player` has open caught up (firing/firing.h), and told if its glow's changed. Nothing if it's no oven.
void tend(Server &server, RemotePlayer *player);
} // namespace

bool use(Server &server, PlayerSAO *sao, v3s16 at)
{
	if (!server.terra().stations.use(server.world(), sao, at))
		return false;
	tell(server, sao->getPlayer());
	tend(server, sao->getPlayer()); // (the time it's stood alone)
	return true;
}

bool heard(Server &server, PlayerSAO *sao, const std::string &name)
{
	if (name != "station.close")
		return false;
	server.terra().stations.close(server.world(), sao);
	tell(server, sao->getPlayer());
	return true;
}

void step(Server &server)
{
	for (const std::string &name : server.terra().stations.step(server.world()))
		if (RemotePlayer *player = server.getEnv().getPlayer(name))
			tell(server, player);
	for (RemotePlayer *player : server.getEnv().getPlayers())
		tend(server, player);
}

namespace {

void tend(Server &server, RemotePlayer *player)
{
	const std::optional<::stations::Stations::Open> open = server.terra().stations.open(player->getName());
	if (!open || !::stations::Stations::oven(open->kind) || !server.terra().firing)
		return;
	const firing::Oven oven = open->kind == ::stations::Stations::Kind::KILN ? firing::Oven::KILN : firing::Oven::FURNACE;
	const firing::Firing::Glow glow = server.terra().firing->tend(server.getEnv().getMap(), *server.getItemDefManager(),
			open->at, oven, server.getEnv().getGameTime());
	if (server.terra().stations.told(player->getName(), (u8)(glow.burn * 100), (u8)(glow.fired * 100)))
		tell(server, player, glow);
}

void tell(Server &server, RemotePlayer *player, firing::Firing::Glow glow)
{
	const std::optional<::stations::Stations::Open> open = server.terra().stations.open(player->getName());
	if (!open) {
		server.setUi(player, "station", "null");
		return;
	}
	Json::Value v;
	static const char *KINDS[] = { "crafting", "storage", "kiln", "furnace" };
	v["kind"] = KINDS[(int)open->kind];
	v["at"]["x"] = open->at.X;
	v["at"]["y"] = open->at.Y;
	v["at"]["z"] = open->at.Z;
	if (open->kind == ::stations::Stations::Kind::STORAGE)
		v["slots"] = open->slots;
	if (::stations::Stations::oven(open->kind)) {
		v["burn"] = glow.burn;
		v["fired"] = glow.fired;
	}
	Json::StreamWriterBuilder w;
	w["indentation"] = "";
	server.setUi(player, "station", Json::writeString(w, v));
}

} // namespace

} // namespace players::stations
