// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// doctest's runner for the game's tests, inside the engine (`terraverse --run-game-tests [doctest's
// options]`): the engine isn't a library a test binary could link yet, so its tests live in it, after
// main has read the settings and found the share directory, as its unit modules do.
//
// TEMP(2026-12-20): one TestGame a process (game.h: the server still reads g_settings, and two games one after
// another in a process were seen to differ: a buggy that drove alone sat still after another's game). So each case
// the options pick runs in a process of its own, the same command asked for that case alone; a run already asked
// for cases by name (-tc), or only listing them, runs as it's asked. Linux only: elsewhere they run in this one, as
// before. Goes when the server's settings are its own.
#define DOCTEST_CONFIG_IMPLEMENT
#include "tests/game/check.h"
#include "tests/game/run.h"

#include <cstdio>
#ifdef _WIN32 // (the CRT names them with an underscore)
#define popen _popen
#define pclose _pclose
#endif
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace {

int eachAlone();
bool asksByName(int argc, char *argv[]);

} // namespace

int run_game_tests(int argc, char *argv[])
{
#ifdef __linux__
	if (!std::getenv("TERRAVERSE_GAME_TEST_ALONE") && !asksByName(argc, argv))
		return eachAlone();
#endif
	doctest::Context context(argc, argv);
	return context.run();
}

namespace {

constexpr const char *ALONE = "TERRAVERSE_GAME_TEST_ALONE=1 ";

// The options that pick cases by name or only list or explain: run as asked.
bool asksByName(int argc, char *argv[])
{
	for (int i = 1; i < argc; i++) {
		const std::string a = argv[i];
		for (const char *by : { "-tc", "--test-case", "-ltc", "--list-test-cases", "-lts", "--list-test-suites", "-h", "--help", "-v", "--version",
				     "-c", "--count" })
			if (a == by || a.rfind(std::string(by) + "=", 0) == 0)
				return true;
	}
	return false;
}

std::string quoted(const std::string &s)
{
	std::string out = "'";
	for (char c : s)
		out += c == '\'' ? std::string("'\\''") : std::string(1, c);
	return out + "'";
}

// This process's own command, as it was started.
std::string command()
{
	std::ifstream in("/proc/self/cmdline", std::ios::binary);
	const std::string all((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	std::string out;
	for (size_t at = 0; at < all.size();) {
		const size_t end = all.find('\0', at);
		out += (out.empty() ? "" : " ") + quoted(all.substr(at, end - at));
		at = end == std::string::npos ? all.size() : end + 1;
	}
	return out;
}

// The cases this command picks, by name (doctest's listing, between its two rules).
std::vector<std::string> cases(const std::string &self, const std::string &more)
{
	FILE *list = popen((ALONE + self + " -ltc" + more + " 2>/dev/null").c_str(), "r");
	if (!list)
		throw std::runtime_error("tests/game: can't list the cases");
	std::vector<std::string> names;
	int rules = 0;
	char line[4096];
	while (std::fgets(line, sizeof line, list)) {
		std::string name(line);
		while (!name.empty() && (name.back() == '\n' || name.back() == '\r'))
			name.pop_back();
		if (name.rfind("=====", 0) == 0)
			rules++;
		else if (rules == 1)
			names.push_back(name);
	}
	if (pclose(list) != 0)
		throw std::runtime_error("tests/game: listing the cases failed");
	return names;
}

int eachAlone()
{
	const std::string self = command();
	const std::vector<std::string> names = cases(self, "");
	// every case it picks skipped (a test red because the code is wrong, citing its job): said, and not a failure
	if (const size_t skipped = names.empty() ? cases(self, " --no-skip").size() : 0; skipped > 0) {
		std::cout << "[tests/game] all " << skipped << " cases these options pick are skipped" << std::endl;
		return 0;
	}
	if (names.empty()) {
		std::cout << "[tests/game] no case passes these options: a test that never ran isn't one that passed" << std::endl;
		return 1;
	}
	std::vector<std::string> failed;
	for (const std::string &name : names) {
		std::string exact; // (a comma in a name is doctest's separator, unless escaped)
		for (char c : name)
			exact += c == ',' ? std::string("\\,") : std::string(1, c);
		if (std::system((ALONE + self + " " + quoted("--test-case=" + exact)).c_str()) != 0)
			failed.push_back(name);
	}
	std::cout << "[tests/game] " << names.size() << " cases, each in a process of its own: " << names.size() - failed.size() << " passed, "
		  << failed.size() << " failed" << std::endl;
	for (const std::string &name : failed)
		std::cout << "[tests/game]   failed: " << name << std::endl;
	return failed.empty() ? 0 : 1;
}

} // namespace
