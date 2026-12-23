// The panels mods open for players (sprint 187): a mod's own piece (view/<name>.vue), centred in the game's
// frame, its props as JSON. The page draws them, the top one taking input; what a panel asks for (its
// defineEmits), and the player closing it, come back as UI events and go on to the mods. Each player's open
// panels go to them whole (the "mod_panels" key) when they change, the last opened on top.
#pragma once

#include "src/server/runtime/mods/sidecar/handlers.h"
#include "src/server/runtime/mods/sidecar/outbox.h"
#include <json/json.h>
#include <map>
#include <string>
#include <vector>

class Server;

namespace modapi {

class Panels {
public:
	struct Opts {
		Server &server;
		sidecar::Outbox &outbox;
	};
	explicit Panels(Opts o);

	sidecar::Entries calls();

	// A UI event from a player's page: one of a panel's ("panel.event", "panel.close"), or false. One
	// for a panel they don't have open is dropped: a client only asks of what it was shown.
	bool heard(const std::string &player, const std::string &name, const Json::Value &payload);
	// A player gone: their panels are forgotten.
	void left(const std::string &player);
	// Every panel closed (a new run of the mods).
	void reset();

private:
	struct Panel {
		std::string mod, id, as, title, props; // props: JSON
		bool bare = false;                     // the view draws its own frame
	};
	// Their panels, sent to them whole.
	void sent(const std::string &player);
	// Where a player's panel is in theirs, or its end.
	std::vector<Panel>::iterator find(const std::string &player, const std::string &mod, const std::string &id);

	Server &m_server;
	sidecar::Outbox &m_outbox;
	std::map<std::string, std::vector<Panel>> m_open; // by player, the last opened last
};

} // namespace modapi
