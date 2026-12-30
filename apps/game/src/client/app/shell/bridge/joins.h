// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <json/json.h>
#include <optional>
#include <string>
#include <variant>

namespace shell {

class Intents;

/*
	A friend's world to go to once the menu is up: asked for from inside a world
	(the page sets it aside, then leaves, so the world is saved first), or by the
	launcher starting the game (--join). The menu's page takes it (join.pending)
	and joins the usual way (social.join), with its own joining screen. The command
	line can name a server on this machine instead, which is gone into with no menu.
	Main thread only, as both verbs are.
*/
class Joins
{
public:
	struct Friend {
		std::string id;   // their ArcLabs account id
		std::string name; // their handle, for the joining screen
	};
	struct Server
	{
		std::string ref; // terra://host:port, read by whoever knows the servers here (LocalServers)
	};
	using Asked = std::variant<Friend, Server>;
	struct Opts {
		Intents &intents;           // the session's: answered in the menu and in a world alike
		std::optional<Asked> first; // from the command line (--join)
	};
	explicit Joins(Opts opts);

	// "<id>:<handle>" or a terra:// ref, as --join gives it; throws std::invalid_argument for anything else.
	static Asked parse(const std::string &arg);
	// The server the command line asked for, once: a menu shown later doesn't join again.
	std::optional<Server> server();

private:
	std::optional<Friend> m_pending;
	std::optional<Server> m_server;
};

} // namespace shell
