// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// What a TestGame and a TestWorld each hold while they're up: a folder of their own, the settings they lend
// the engine, and the guard that there's one of them a process.
#pragma once

#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/platform/system/filesys.h"
#include <atomic>
#include <map>
#include <optional>
#include <string>

namespace game_test {

// Settings the engine reads, by name, over its defaults; nothing from the machine's own config.
using Settings = std::map<std::string, std::string>;

namespace hold {

// A folder of the test's own, gone with it.
class Scratch
{
public:
	Scratch() : m_path(fs::CreateTempDir())
	{
		if (m_path.empty())
			throw BaseException("tests/game: no temporary folder could be made");
	}
	~Scratch() { fs::RecursiveDelete(m_path); }
	Scratch(const Scratch &) = delete;
	Scratch &operator=(const Scratch &) = delete;
	const std::string &path() const { return m_path; }

private:
	std::string m_path;
};

// TEMP(2026-12-19): the game's settings lent to g_settings, which the server still reads, and the
// process's own given back when the game goes. Gone once the server is given its settings.
class LentSettings
{
public:
	explicit LentSettings(const Settings &mine)
	{
		for (const auto &[name, value] : mine) {
			std::string was;
			m_was.emplace(name, g_settings->getNoEx(name, was) ? std::optional(was) : std::nullopt);
			g_settings->set(name, value);
		}
	}
	~LentSettings()
	{
		for (const auto &[name, was] : m_was) {
			if (was)
				g_settings->set(name, *was);
			else
				g_settings->remove(name);
		}
	}
	LentSettings(const LentSettings &) = delete;
	LentSettings &operator=(const LentSettings &) = delete;

private:
	std::map<std::string, std::optional<std::string>> m_was;
};

// TEMP(2026-12-19): held while a game is, so a second is refused rather than sharing g_settings.
class OnlyOne
{
public:
	OnlyOne()
	{
		if (s_held.exchange(true))
			throw BaseException("tests/game: one TestGame or TestWorld a process, while the server reads g_settings");
	}
	~OnlyOne() { s_held = false; }
	OnlyOne(const OnlyOne &) = delete;
	OnlyOne &operator=(const OnlyOne &) = delete;

private:
	static inline std::atomic<bool> s_held{ false };
};

} // namespace hold

} // namespace game_test
