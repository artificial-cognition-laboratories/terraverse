// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <string>

class Client;
namespace shell { class Ui; }

/*
	The game's keys a mod has taken (sprint 187): a screen's key (the wiki's G) that the server says is a mod's
	(the UI value "keys", server/game/modapi/keys) is sent to it as the "key" UI event, and its screen isn't opened.
	The server decides what it does; nothing's predicted.
*/
namespace keys {

class Taken
{
public:
	struct Opts
	{
		Client *client;
		const shell::Ui &ui;
	};
	explicit Taken(const Opts &opts) : m_opts(opts) {}

	// `key` ("wiki") pressed: true when a mod has it, and it's gone to the server; false, the game's own.
	bool pressed(const std::string &key);

private:
	Opts m_opts;
};

} // namespace keys
