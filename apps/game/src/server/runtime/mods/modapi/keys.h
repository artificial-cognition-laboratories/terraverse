// The game's keys mods take (sprint 187): a screen's key (the wiki's G), pressed, goes to the mod that took it
// instead of opening its screen. Which are taken, and what each does now, go to every player whole (the "keys"
// key: { wiki: "Shop" }), at join and when it changes; their client sends a press back as the "key" UI event.
#pragma once

#include "src/server/runtime/mods/sidecar/handlers.h"
#include "src/server/runtime/mods/sidecar/outbox.h"
#include <json/json.h>
#include <map>
#include <string>

class Server;
class RemotePlayer;

namespace modapi {

class Keys {
public:
	struct Opts {
		Server &server;
		sidecar::Outbox &outbox;
	};
	explicit Keys(Opts o);

	sidecar::Entries calls();

	// A UI event from a player's client: a taken key pressed ("key"), or false.
	bool heard(const std::string &player, const std::string &name, const Json::Value &payload);
	// A player come: told which keys are taken.
	void joined(const std::string &player);
	// Every key given back (a new run of the mods).
	void reset();

private:
	struct Taken {
		std::string mod, label;
	};
	// Which are taken, as players are told it.
	std::string shown() const;
	// To every player, or one.
	void sent(RemotePlayer *only = nullptr);

	Server &m_server;
	sidecar::Outbox &m_outbox;
	std::map<std::string, Taken> m_taken; // by key
};

} // namespace modapi
