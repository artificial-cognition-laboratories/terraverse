// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <include/cef_browser.h>
#include <json/json.h>
#include <memory>

namespace shell {

class Bridge;
class Console;
class Memory;

/*
	What the debugger's page is streamed, built and sent on a thread of its own: the frames and the connection's
	events (about 27 times a second), the log, the memory samples, and once a second the process and the server.
	Every source is read under its own lock, so none of it lands in the game's frame (sprint 136: up to 5 ms a
	message, on the main thread, before).
*/
class Feeds
{
public:
	struct Opts {
		Bridge &bridge;
		const Console &console;
		const Memory &memory;
	};
	explicit Feeds(Opts opts);
	~Feeds(); // its thread stopped

	// A page that's just said it's ready: it has nothing yet, so it's sent everything kept.
	void fresh(CefRefPtr<CefBrowser> browser);
	// Its page gone (a reload, a crash): nothing's sent until the next says it's ready.
	void gone();
	// Streamed only while the panel shows; what came while hidden is sent on showing.
	void shown(bool shown);
	// The server as the main thread last described it (it reads the game): sent with the process's next sample.
	void server(Json::Value described);

private:
	struct Impl;
	std::unique_ptr<Impl> m;
};

} // namespace shell
