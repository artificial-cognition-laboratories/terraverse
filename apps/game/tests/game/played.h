// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// A staged game played by a body (sprint 196; was holdout.cpp's own): a TestGame on a game as the menu plays it, a
// body (`--body`) joined to it over the network, driven by JSON lines on its stdin, and a script of stages, each done
// and then waited for in the server's log or the body's. Holdout's and Delve's headless checks are scripts of these.
//
// Threads: the test's (the server's); the body is a process of its own, its stdin a pipe this owns.
#pragma once

#include "src/engine/platform/system/log_internal.h"
#include "tests/game/game.h"
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace game_test {

class Played
{
public:
	enum class Heard { Server, Body };
	// One step: `go` on entering, then until `pattern` is heard `times` times or `seconds` pass (a check that fails,
	// then on: the rest still say what they say). No pattern: only a wait.
	struct Stage
	{
		const char *what;
		std::function<void()> go;
		std::string pattern;
		double seconds;
		int times = 1;
		Heard in = Heard::Server;
	};
	struct Opts
	{
		TestGame &game;
		CaptureLogOutput &log; // made before the game boots, so its start is heard too
		std::string body_log; // where the body's log is written
		std::string binary;   // the engine the body runs
	};
	// The body started and joining (as "body", an admin by the run's secret: the caller gives it the role).
	explicit Played(Opts o);
	~Played();
	Played(const Played &) = delete;
	Played &operator=(const Played &) = delete;

	void send(const std::string &line);
	void say(const std::string &words);
	void ui(const std::string &name, const std::string &payload);
	// Every stage in turn, each checked; what the server logged, all of it, returned.
	std::string play(const std::vector<Stage> &stages);

	// The environment's, or `otherwise`.
	static std::string env(const char *name, const char *otherwise);
	static int count(const std::string &text, const std::string &pattern);

private:
	TestGame &m_game;
	CaptureLogOutput &m_log;
	std::string m_body_log;
	FILE *m_body;
};

} // namespace game_test
