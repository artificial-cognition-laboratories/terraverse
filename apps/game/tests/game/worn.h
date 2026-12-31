// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// A body worn as a mind wears one (sprint 209): `--body` joined to a TestGame over the network, asked skills over its
// pipe and answered, the server's clock turned while it's waited for.
//
// Threads: the test's (the server's); the body is a process of its own, its stdin a pipe this owns, its stdout a file.
#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "tests/game/game.h"
#include <cstdio>
#include <functional>
#include <json/json.h>
#include <map>
#include <string>
#include <vector>

class PlayerSAO;

namespace game_test {

class Worn
{
public:
	struct Opts
	{
		TestGame &game;
		std::string fit = ""; // JSON (client/app/headless/fit.h); none: a whole body, blind
		std::string name = "body";
		std::string folder; // where what it says and its log are written
	};
	// Joined and in the world, its hello heard: or the test fails.
	explicit Worn(Opts o);
	~Worn();
	Worn(const Worn &) = delete;
	Worn &operator=(const Worn &) = delete;

	// A skill asked for and answered: its last update { state, result, error }; null if it never was, in `seconds`.
	// `each` is called with every server step, as it goes.
	Json::Value ask(const std::string &name, const std::string &args, float seconds = 20, const std::function<void(float at)> &each = nullptr);
	// Only asked: its id. And its last update, for as long as it's waited for.
	std::string begin(const std::string &name, const std::string &args);
	Json::Value wait(const std::string &id, float seconds, const std::function<void(float at)> &each = nullptr);
	void cancel(const std::string &id);
	void send(const Json::Value &message);
	void run(float seconds);
	// Told to leave, and gone: what its process ended with, 0 unless it crashed. Nothing's asked of it after.
	int leave();

	const Json::Value &hello() const { return m_hello; }
	// How many readings it's said on a channel, and how many progress updates of an id.
	int read(const std::string &channel) const { return m_reads.count(channel) ? m_reads.at(channel) : 0; }
	int progress(const std::string &id) const { return m_progress.count(id) ? m_progress.at(id) : 0; }
	// Every reading on a channel, as it came: { v } or { text }.
	const std::vector<Json::Value> &readings(const std::string &channel) { return m_readings[channel]; }
	// A command on a control: held for as long as one is (Motor::HOLD).
	void command(const std::string &channel, const std::string &values);
	// A command said over and over for some seconds, as a mind's loop says it.
	void hold(const std::string &channel, const std::string &values, float seconds);
	const std::vector<Json::Value> &refused() const { return m_refused; } // commands it was told no to
	// Things put in its slots; how many of one it has, the server's word; its health.
	void give(const std::string &item, u16 count = 1);
	int has(const std::string &item) const;
	PlayerSAO *sao() const;
	const Json::Value &truth() const { return m_truth; } // the last
	v3f foot() const; // nodes, the server's word
	void put(v3f foot);
	// s of processor its process has had, all its threads (Linux; elsewhere 0).
	double cpu() const;

private:
	void hear();

	Opts o;
	FILE *m_body;
	std::string m_said;
	std::streamoff m_heard = 0;
	int m_asked = 0;
	Json::Value m_hello, m_truth;
	std::map<std::string, int> m_reads, m_progress;
	std::map<std::string, std::vector<Json::Value>> m_readings;
	std::vector<Json::Value> m_refused;
	int m_said_commands = 0;
	std::map<std::string, Json::Value> m_ends;
};

} // namespace game_test
