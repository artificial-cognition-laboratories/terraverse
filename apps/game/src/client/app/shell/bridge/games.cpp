// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/bridge/games.h"
#include "library/platform/error/error.h"
#include "src/client/app/shell/errors.gen.h"
#include "src/server/world/load/universe.h"
#include "src/shared/platform/system/filesys.h"
#include "src/shared/platform/system/log.h"
#include "src/shared/platform/settings/settings.h"
#include <fstream>
#include <regex>

namespace shell {

Json::Value Games::list() const
{
	Json::Value out(Json::arrayValue);
	for (const fs::DirListNode &d : fs::GetDirListing(m_opts.shipped)) {
		if (!d.dir)
			continue;
		const Json::Value game = read(d.name);
		Json::Value row(Json::objectValue);
		row["name"] = d.name;
		row["title"] = game["title"];
		row["description"] = game["description"];
		out.append(row);
	}
	return out;
}

WorldSpec Games::world(const std::string &name) const
{
	// (a name from the page: only one the install ships, never a path)
	if (!std::regex_match(name, std::regex("[a-z0-9_-]+")) || !fs::IsDir(m_opts.shipped + DIR_DELIM + name))
		err::fail(shell::errors::GameUnknown, { .detail = name });
	const Json::Value game = read(name);
	const std::string title = game["title"].asString();
	const std::string path = m_opts.home + DIR_DELIM + name + DIR_DELIM "world";
	if (!fs::PathExists(path + DIR_DELIM "world.mt")) {
		const SubgameSpec spec = findSubgame(m_opts.gameid);
		if (!spec.isValid())
			err::fail(shell::errors::GameWontStart, { .detail = "the game '" + m_opts.gameid + "' isn't installed" });
		// (its parent only: a world's folder that's there already is taken, and it's made beside it as world_1;
		// one left half made by a failed first time goes)
		fs::RecursiveDelete(path);
		if (!fs::CreateAllDirs(m_opts.home + DIR_DELIM + name))
			err::fail(shell::errors::FileUnwritable, { .detail = path });
		universe::make(path, title, spec, game["system"].asString());
		// a game is survival: what select() makes the engine's
		Settings conf;
		const std::string mt = path + DIR_DELIM "world.mt";
		if (!conf.readConfigFile(mt.c_str()))
			err::fail(shell::errors::FileUnreadable, { .detail = mt });
		conf.setBool("creative_mode", false);
		conf.setBool("enable_damage", true);
		if (!conf.updateConfigFile(mt.c_str()))
			err::fail(shell::errors::FileUnwritable, { .detail = mt });
		actionstream << "shell: made " << title << "'s world at " << path << std::endl;
	}
	// its rules this build's: the shipped server folder, over whatever it had
	const std::string server = path + DIR_DELIM "server";
	fs::RecursiveDelete(server);
	if (!fs::CopyDir(m_opts.shipped + DIR_DELIM + name, server))
		err::fail(shell::errors::FileUnwritable, { .detail = server });
	return WorldSpec(path, title, m_opts.gameid);
}

Json::Value Games::read(const std::string &name) const
{
	const std::string path = m_opts.shipped + DIR_DELIM + name + DIR_DELIM "game.json";
	std::ifstream in(path);
	Json::Value game;
	Json::CharReaderBuilder b;
	std::string why;
	if (!in || !Json::parseFromStream(b, in, &game, &why) || !game["title"].isString() || !game["system"].isString())
		err::fail(shell::errors::GameUnreadable, { .detail = path + (why.empty() ? "" : ": " + why) });
	return game;
}

} // namespace shell
