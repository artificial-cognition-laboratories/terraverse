// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/bridge/worlds.h"
#include "library/platform/error/error.h"
#include "src/client/app/shell/errors.gen.h"
#include "src/client/app/shell/bridge/bridge.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/system/porting.h"
#include "src/engine/build/keep/universe.h"
#include "src/engine/platform/settings/settings.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include "src/engine/platform/util/text/string.h"
#include <algorithm>
#include <ctime>

namespace shell {

std::vector<WorldSpec> Worlds::list() const
{
	std::vector<WorldSpec> ours;
	for (const auto &world : getAvailableWorlds()) {
		if (world.gameid == m_gameid)
			ours.push_back(world);
	}
	return ours;
}

/*
	Which world settings the page may write at creation. The engine's own
	creative_mode / enable_damage take effect now; tf_* keys are this game's
	rules and generation settings, read by its Lua (and terragen) as those
	systems exist. Values are single words or numbers.
*/
static void validateSetting(const std::string &key, const Json::Value &value)
{
	bool engine = key == "creative_mode" || key == "enable_damage";
	bool ours = key.size() > 3 && key.rfind("tf_", 0) == 0 &&
			key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") == std::string::npos;
	if (!engine && !ours)
		err::fail(shell::errors::BadIntent, { .detail = "\"" + key + "\" is not a world setting this menu may write" });
	if (!value.isBool() && !value.isNumeric() && !value.isString())
		err::fail(shell::errors::BadIntent, { .detail = key + " must be a word, number or true/false" });
	if (value.isString() && value.asString().find_first_of("\n\r\"") != std::string::npos)
		err::fail(shell::errors::BadIntent, { .detail = key + " has characters a setting can't hold" });
}

terragen::WorldCode readWorldCode(const std::string &code)
{
	return terragen::WorldCode::decode(code); // (a code that isn't one fails with terragen's own errors)
}

static std::string settingText(const Json::Value &value)
{
	if (value.isBool())
		return value.asBool() ? "true" : "false";
	if (value.isString())
		return value.asString();
	return value.asString(); // numbers: jsoncpp's own formatting
}

WorldSpec Worlds::create(const std::string &name, const std::string &code,
		const Json::Value &settings) const
{
	readWorldCode(code); // refused before anything is written
	if (!settings.isObject())
		err::fail(shell::errors::BadIntent, { .detail = "world settings must be an object" });
	for (const auto &key : settings.getMemberNames())
		validateSetting(key, settings[key]);

	std::string trimmed(trim(std::string_view(name)));
	if (trimmed.empty())
		err::fail(shell::errors::WorldNeedsName);

	SubgameSpec game = findSubgame(m_gameid);
	if (!game.isValid())
		throw BaseException("shell: game '" + m_gameid + "' is not installed");

	std::string path = porting::path_user + DIR_DELIM "worlds" DIR_DELIM +
			sanitizeDirName(trimmed, "world_");
	if (fs::PathExists(path))
		err::fail(shell::errors::WorldExists, { .detail = trimmed });

	universe::make({ .path = path, .name = trimmed, .game = game, .code = code,
		.atlas_debug = g_settings->getBool("planet_atlas_debug") }); // (a code that isn't one fails with terragen's own errors)
	if (!settings.empty()) {
		std::string conf = path + DIR_DELIM "world.mt";
		Settings world;
		if (!world.readConfigFile(conf.c_str()))
			throw BaseException("shell: could not read " + conf);
		for (const auto &key : settings.getMemberNames())
			world.set(key, settingText(settings[key]));
		if (!world.updateConfigFile(conf.c_str()))
			throw BaseException("shell: could not write " + conf);
	}
	actionstream << "shell: created world " << trimmed << " at " << path << std::endl;
	return WorldSpec(path, trimmed, m_gameid);
}

void Worlds::remove(const std::string &path) const
{
	WorldSpec world = find(path);
	if (!fs::RecursiveDelete(world.path))
		throw BaseException("shell: could not delete world at " + world.path);
	actionstream << "shell: deleted world " << world.name << " at " << world.path << std::endl;
}

void Worlds::pin(const std::string &path, bool pinned) const
{
	WorldSpec world = find(path);
	std::string conf = world.path + DIR_DELIM "world.mt";
	Settings settings;
	if (!settings.readConfigFile(conf.c_str()))
		throw BaseException("shell: could not read " + conf);
	settings.setBool("tf_pinned", pinned);
	if (!settings.updateConfigFile(conf.c_str()))
		throw BaseException("shell: could not save " + conf);
}

void Worlds::rename(const std::string &path, const std::string &name) const
{
	WorldSpec world = find(path);
	const std::string trimmed(trim(std::string_view(name)));
	if (trimmed.empty())
		err::fail(shell::errors::WorldNeedsName);
	std::string conf = world.path + DIR_DELIM "world.mt";
	Settings settings;
	if (!settings.readConfigFile(conf.c_str()))
		throw BaseException("shell: could not read " + conf);
	settings.set("world_name", trimmed);
	if (!settings.updateConfigFile(conf.c_str()))
		throw BaseException("shell: could not save " + conf);
}

void Worlds::select(const WorldSpec &world) const
{
	std::string conf = world.path + DIR_DELIM "world.mt";
	Settings settings;
	if (!settings.readConfigFile(conf.c_str()))
		throw BaseException("shell: could not read " + conf);
	for (const char *key : { "creative_mode", "enable_damage" }) {
		if (settings.exists(key))
			g_settings->setBool(key, settings.getBool(key));
	}
	settings.set("tf_last_opened", std::to_string(std::time(nullptr)));
	if (!settings.updateConfigFile(conf.c_str()))
		throw BaseException("shell: could not save " + conf);
}

std::optional<int64_t> Worlds::lastOpened(const WorldSpec &world) const
{
	Settings settings;
	if (!settings.readConfigFile((world.path + DIR_DELIM "world.mt").c_str()) || !settings.exists("tf_last_opened"))
		return std::nullopt;
	const std::string v = settings.get("tf_last_opened");
	try {
		size_t used = 0;
		const int64_t t = std::stoll(v, &used);
		if (used == v.size())
			return t;
	} catch (const std::exception &) {
	}
	throw BaseException("shell: " + world.path + " says it was last opened at '" + v + "', which isn't a time");
}

std::optional<std::string> Worlds::lastVisited() const
{
	std::optional<std::string> code;
	int64_t latest = 0;
	for (const WorldSpec &w : list()) {
		const std::optional<int64_t> t = lastOpened(w);
		if (!t || *t <= latest)
			continue;
		Settings meta("[end_of_params]");
		if (!meta.readConfigFile((w.path + DIR_DELIM "map_meta.txt").c_str()) || !meta.exists("mgterra_code"))
			continue; // not a terra world (no system to show)
		try {
			terragen::WorldCode::decode(meta.get("mgterra_code"));
		} catch (const err::Error &) {
			continue; // an older build's code (TF5): this build can't make its system
		}
		latest = *t;
		code = meta.get("mgterra_code");
	}
	return code;
}

WorldSpec Worlds::find(const std::string &path) const
{
	// Only paths we listed: the page never names an arbitrary directory.
	for (const auto &world : list()) {
		if (world.path == path)
			return world;
	}
	err::fail(shell::errors::WorldGone);
}

} // namespace shell
