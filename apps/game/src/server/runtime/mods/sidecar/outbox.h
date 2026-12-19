// What happened in the universe, for the mods' next window: each event as the wire carries it
// ([kind, …]), queued by whatever saw it happen. Join, leave and command always go; the rest
// only while a mod has a handler for them (it asks with events.want), so a server with nobody
// listening encodes nothing.
//
// The server thread posts and the sidecar takes, on that same thread, between windows.
#pragma once

#include "src/server/runtime/mods/sidecar/handlers.h"
#include <bitset>
#include <functional>
#include <string>
#include <vector>

namespace sidecar {

class Outbox {
public:
	// Whether anyone would hear it: look before working out what to post.
	bool wants(Event event) const;
	// An event and its `n` values, written by `values`. Dropped if nobody wants it.
	void post(Event event, u32 n, const std::function<void(mp::Writer &)> &values);

	void joined(const std::string &player);
	void left(const std::string &player);
	// `player` "" from the console.
	void command(const std::string &player, const std::string &name, const std::string &text);

	// What's queued, each event whole, emptying it.
	std::vector<std::string> take();
	// A new sidecar: it subscribes again as its mods load, and what was queued for the last is lost.
	void reset();

	// events.want [event, on]
	Entries calls();

private:
	std::bitset<256> m_wanted;
	std::vector<std::string> m_queued;
};

} // namespace sidecar
