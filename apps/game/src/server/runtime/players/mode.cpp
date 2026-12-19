// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/runtime/players/mode.h"
#include "src/server/platform/access/access.h"
#include "src/server/server.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/objects/hud_element.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/platform/settings/settings.h"
#include <algorithm>
#include <iterator>

namespace mode {

namespace {

const char *KEY = "tf_mode";
const char *const CREATIVES[] = { "core:creative", "core:fly", "core:fast", "core:noclip", "core:give" };

Mode world();

} // namespace

Mode of(const PlayerSAO &sao)
{
	const std::string kept = const_cast<PlayerSAO &>(sao).getMeta().getString(KEY);
	if (kept == "creative")
		return Mode::Creative;
	if (kept == "survival")
		return Mode::Survival;
	return world();
}

Mode of(Server *server, const std::string &name)
{
	RemotePlayer *player = server->getEnv().getPlayer(name);
	PlayerSAO *sao = player ? player->getPlayerSAO() : nullptr;
	return sao ? of(*sao) : world();
}

bool creatives(const std::string &permission)
{
	return std::find(std::begin(CREATIVES), std::end(CREATIVES), permission) != std::end(CREATIVES);
}

void permissions(Mode mode, std::set<std::string> &privs)
{
	for (const char *p : CREATIVES)
		if (mode == Mode::Creative)
			privs.insert(p);
		else
			privs.erase(p);
}

bool mayCreate(Server *server, const std::string &name)
{
	return world() == Mode::Creative || server->access().can(name, "core:creative");
}

void set(Server *server, PlayerSAO &sao, Mode mode)
{
	sao.getMeta().setString(KEY, mode == Mode::Creative ? "creative" : "survival");
	server->reportPrivsModified(sao.getPlayer()->getName());
	apply(server, sao);
}

void apply(Server *server, PlayerSAO &sao)
{
	RemotePlayer *player = sao.getPlayer();
	const bool on = creative(sao);
	// health and breath that can't change get no bars
	const bool bars = !on && g_settings->getBool("enable_damage");
	server->hudSetFlags(player, bars ? HUD_FLAG_HEALTHBAR_VISIBLE | HUD_FLAG_BREATHBAR_VISIBLE : 0,
			HUD_FLAG_HEALTHBAR_VISIBLE | HUD_FLAG_BREATHBAR_VISIBLE);
	ItemGroupList armor = sao.getArmorGroups();
	if (on || !g_settings->getBool("enable_damage"))
		armor["immortal"] = 1;
	else
		armor.erase("immortal");
	sao.setArmorGroups(armor);
	server->setUi(player, "creative", on ? "true" : "false");
}

namespace {

Mode world()
{
	return g_settings->getBool("creative_mode") ? Mode::Creative : Mode::Survival;
}

} // namespace

} // namespace mode
