// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/game/played.h"

#include "library/vendors/doctest/doctest.h"
#include <cstdlib>
#include <fstream>
#include <regex>
#include <sstream>
#ifdef _WIN32 // (the CRT names them with an underscore)
#define popen _popen
#define pclose _pclose
#endif

namespace game_test {

namespace {
std::string text(const std::string &path);
}

Played::Played(Opts o) :
	m_game(o.game),
	m_log(o.log),
	m_body_log(o.body_log),
	m_body(popen(("exec " + o.binary + " --body --address 127.0.0.1 --port " + std::to_string(o.game.port()) +
			" --name body > " + o.body_log + " 2>&1").c_str(), "w"))
{
	REQUIRE(m_body);
}

Played::~Played()
{
	send(R"({"t":"leave"})");
	pclose(m_body);
}

void Played::send(const std::string &line)
{
	fputs((line + "\n").c_str(), m_body);
	fflush(m_body);
}

void Played::say(const std::string &words)
{
	send(R"({"t":"say","text":")" + words + R"("})");
}

void Played::ui(const std::string &name, const std::string &payload)
{
	send(R"({"t":"ui","name":")" + name + R"(","payload":)" + payload + "}");
}

std::string Played::play(const std::vector<Stage> &stages)
{
	std::string said; // everything the server's logged so far
	size_t at = 0;
	double waited = 0;
	bool entered = false;
	m_game.serve([&](float dtime) {
		for (const auto &e : m_log.take())
			said += e.combined + "\n";
		const Stage &s = stages[at];
		if (!entered) {
			entered = true;
			MESSAGE(std::string(s.what));
			if (s.go)
				s.go();
		}
		waited += dtime;
		const bool heard = !s.pattern.empty() && count(s.in == Heard::Server ? said : text(m_body_log), s.pattern) >= s.times;
		if (s.pattern.empty() ? waited < s.seconds : !heard && waited < s.seconds)
			return true;
		if (!s.pattern.empty())
			CHECK_MESSAGE(heard, std::string(s.what), " (not heard in ", s.seconds, " s: ", s.pattern, ")");
		waited = 0;
		entered = false;
		return ++at < stages.size();
	});
	return said;
}

std::string Played::env(const char *name, const char *otherwise)
{
	const char *v = std::getenv(name);
	return v && *v ? v : otherwise;
}

int Played::count(const std::string &text, const std::string &pattern)
{
	const std::regex re(pattern);
	return (int)std::distance(std::sregex_iterator(text.begin(), text.end(), re), std::sregex_iterator());
}

namespace {

std::string text(const std::string &path)
{
	std::ifstream in(path);
	std::stringstream all;
	all << in.rdbuf();
	return all.str();
}

} // namespace

} // namespace game_test
