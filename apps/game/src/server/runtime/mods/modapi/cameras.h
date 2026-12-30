// Players' cameras, as mods take them (sprint 207): a shot played for one, its cues, its end; and a film's
// own part, where the game's taking its frames (client/app/film). A shot goes to its player's client as the
// "camera" UI value, whole, and the client says back when it's rolling and when it's done.
#pragma once

#include "src/server/runtime/mods/sidecar/handlers.h"
#include "src/server/runtime/mods/sidecar/outbox.h"
#include <json/json.h>
#include <set>
#include <string>

class RemotePlayer;
class Server;

namespace modapi {

class Cameras {
public:
	struct Opts {
		Server &server;
		sidecar::Outbox &outbox;
	};
	explicit Cameras(Opts o);

	sidecar::Entries calls();

	// A UI event from a player's client: one of its camera's ("camera.rolling", "camera.done"), or false.
	bool heard(const std::string &player, const std::string &name, const Json::Value &payload);
	// Every camera let go (a new run of the mods).
	void reset();

private:
	RemotePlayer &player(const std::string &name) const; // or refused
	Server &m_server;
	sidecar::Outbox &m_outbox;
	std::set<std::string> m_playing; // whose cameras are taken
};

} // namespace modapi
