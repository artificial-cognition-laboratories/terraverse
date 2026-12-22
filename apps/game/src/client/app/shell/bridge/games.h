// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/build/define/content/subgames.h"
#include <json/json.h>
#include <string>

namespace shell {

/*
	The games this install ships (sprint 186: Holdout), each a server folder staged into the share's
	servers/<name> with a game.json (title, description, system: scripts/stage-runtime.sh). A game is
	played as a world of the home's own, games/<name>/world, made from its system the first time (and again, the old one set aside, when the game's system changes) and
	given the shipped server folder again each time, so the rules are always this build's.
*/
class Games
{
public:
	struct Opts {
		std::string shipped; // the share's servers/
		std::string home;    // where their worlds are kept: the home's games/
		std::string gameid;  // the engine's game, its worlds' gameid
	};
	explicit Games(Opts o) : m_opts(std::move(o)) {}

	// What the page shows (bridge Game[]): each one's name, title, description, package, mods and readme.
	Json::Value list() const;
	// Its world, made the first time, its server folder this build's. Fails (shell/errors.json).
	WorldSpec world(const std::string &name) const;

private:
	Json::Value read(const std::string &name) const;
	static Json::Value readJson(const std::string &path);
	static std::string readText(const std::string &path);
	// A file's text, or empty when there's none.
	static std::string readFile(const std::string &path);
	Opts m_opts;
};

} // namespace shell
