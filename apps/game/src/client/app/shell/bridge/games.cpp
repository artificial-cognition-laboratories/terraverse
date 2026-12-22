// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/platform/settings/settings.h"
#include "src/client/app/shell/bridge/games.h"
#include "library/platform/error/error.h"
#include "src/client/app/shell/errors.gen.h"
#include "src/engine/build/keep/universe.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/system/log.h"
#include <fstream>
#include <iterator>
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
		// its page (the library's GamePage): the package it is, the mods it runs, its readme
		const Json::Value pkg = readJson(m_opts.shipped + DIR_DELIM + d.name + DIR_DELIM "package.json");
		if (!pkg["name"].isString())
			err::fail(shell::errors::GameUnreadable, { .detail = d.name + "/package.json has no name" });
		row["package"] = pkg["name"];
		row["mods"] = Json::Value(Json::arrayValue);
		// its own (a folder of the game's: file:./…) aren't published; the rest are packages it refers to
		for (const std::string &name : pkg["dependencies"].getMemberNames()) {
			const Json::Value &spec = pkg["dependencies"][name];
			if (!spec.isString())
				err::fail(shell::errors::GameUnreadable, { .detail = d.name + "/package.json: " + name + " has no version" });
			Json::Value mod(Json::objectValue);
			mod["name"] = name;
			mod["own"] = spec.asString().rfind("file:./", 0) == 0;
			row["mods"].append(mod);
		}
		const std::string readme = m_opts.shipped + DIR_DELIM + d.name + DIR_DELIM "README.md";
		row["readme"] = fs::PathExists(readme) ? Json::Value(readText(readme)) : Json::Value();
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
	const std::string home = m_opts.home + DIR_DELIM + name;
	const std::string path = home + DIR_DELIM "world";
	const std::string code = game["system"].asString();
	// the code its world was made from: one made from another (the game's land changed: flat where it was hills) is
	// for land the game no longer has, so it's set aside (world.old-N, kept, never deleted) and made again; one with
	// no record is from before worlds kept one, and goes the same way
	const std::string made_from = home + DIR_DELIM "made-from";
	if (fs::PathExists(path + DIR_DELIM "world.mt") && readFile(made_from) != code) {
		std::string aside;
		for (int n = 1; fs::PathExists(aside = home + DIR_DELIM "world.old-" + std::to_string(n)); n++) {}
		if (!fs::Rename(path, aside))
			err::fail(shell::errors::FileUnwritable, { .detail = path + " to " + aside });
		actionstream << "shell: " << title << "'s world was made from another code; kept at " << aside << std::endl;
	}
	if (!fs::PathExists(path + DIR_DELIM "world.mt")) {
		const SubgameSpec spec = findSubgame(m_opts.gameid);
		if (!spec.isValid())
			err::fail(shell::errors::GameWontStart, { .detail = "the game '" + m_opts.gameid + "' isn't installed" });
		// (its parent only: a world's folder that's there already is taken, and it's made beside it as world_1;
		// one left half made by a failed first time goes)
		fs::RecursiveDelete(path);
		if (!fs::CreateAllDirs(m_opts.home + DIR_DELIM + name))
			err::fail(shell::errors::FileUnwritable, { .detail = path });
		universe::make({ .path = path, .name = title, .game = spec, .code = code,
			.atlas_debug = g_settings->getBool("planet_atlas_debug") });
		if (!fs::safeWriteToFile(made_from, code))
			err::fail(shell::errors::FileUnwritable, { .detail = made_from });
		actionstream << "shell: made " << title << "'s world at " << path << std::endl;
	}
	// its rules (server.config.ts) and mods this build's: the shipped server folder, over whatever it had
	const std::string server = path + DIR_DELIM "server";
	fs::RecursiveDelete(server);
	if (!fs::CopyDir(m_opts.shipped + DIR_DELIM + name, server))
		err::fail(shell::errors::FileUnwritable, { .detail = server });
	return WorldSpec(path, title, m_opts.gameid);
}

Json::Value Games::read(const std::string &name) const
{
	const std::string path = m_opts.shipped + DIR_DELIM + name + DIR_DELIM "game.json";
	const Json::Value game = readJson(path);
	if (!game["title"].isString() || !game["system"].isString())
		err::fail(shell::errors::GameUnreadable, { .detail = path + ": no title or system" });
	return game;
}

Json::Value Games::readJson(const std::string &path)
{
	std::ifstream in(path);
	Json::Value value;
	Json::CharReaderBuilder b;
	std::string why;
	if (!in || !Json::parseFromStream(b, in, &value, &why))
		err::fail(shell::errors::GameUnreadable, { .detail = path + (why.empty() ? "" : ": " + why) });
	return value;
}

std::string Games::readFile(const std::string &path)
{
	return fs::PathExists(path) ? readText(path) : std::string();
}

std::string Games::readText(const std::string &path)
{
	std::ifstream in(path, std::ios::binary);
	if (!in)
		err::fail(shell::errors::GameUnreadable, { .detail = path });
	return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

} // namespace shell
