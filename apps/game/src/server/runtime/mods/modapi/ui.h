// What mods show players (sprint 185): pieces on their HUD, each at an anchor the game owns, and toasts.
// A piece is data: its kind (a stock `ui:` piece, or a mod's own), and its props as JSON; the page draws it.
// Each player's pieces go to them whole (the "mod_hud" key) when they change, in mod load order.
#pragma once

#include "src/server/runtime/mods/sidecar/handlers.h"
#include <map>
#include <string>
#include <vector>

class Server;

namespace modapi {

class Ui {
public:
	struct Opts {
		Server &server;
	};
	explicit Ui(Opts o);

	sidecar::Entries calls();

	// `text` shown to `player` for `seconds`, as a mod's ui.toast is.
	void toast(const std::string &player, const std::string &text, double seconds);
	// A player gone: what they were shown is forgotten.
	void left(const std::string &player);
	// Every piece taken away (a new run of the mods).
	void reset();

private:
	struct Piece {
		std::string mod, id, at, as, props; // props: JSON
	};
	// Their pieces, sent to them whole.
	void sent(const std::string &player);

	Server &m_server;
	std::map<std::string, std::vector<Piece>> m_shown; // by player, in the order first shown
	u32 m_toasts = 0;                                     // each toast's number, so the page shows it once
};

} // namespace modapi
