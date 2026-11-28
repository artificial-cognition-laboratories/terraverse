// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <json/json.h>
#include <map>
#include <optional>
#include <string>

namespace figure { class Library; }

namespace shell {

class Inspectors;

/*
	The figure's moves in the debugger's Body tab (sprint 130): every role in the catalogue the figures play, its
	variants and which is chosen. Choosing one swaps it in at once for every figure (figure::Library::choose); "make
	default" writes the choice to picks.json, which bun bake:motion makes motion.json from. Only a source checkout has
	a picks.json to write: an installed game browses and chooses, and keeps nothing.
*/
class MotionPicks
{
public:
	struct Opts
	{
		Inspectors &inspectors;
		figure::Library &library;
		std::string picks; // picks.json's path, or "" where there's none (motionPicksPath())
	};
	explicit MotionPicks(Opts o);
	~MotionPicks();
	MotionPicks(const MotionPicks &) = delete;
	MotionPicks &operator=(const MotionPicks &) = delete;

private:
	Json::Value describe() const;
	std::optional<std::string> act(const std::string &control, const Json::Value &value);
	std::optional<std::string> makeDefault(const std::string &role);

	Inspectors &m_inspectors;
	figure::Library &m_library;
	std::string m_picks;
	std::map<std::string, std::string> m_defaults; // each role's chosen, as picks.json has it
};

} // namespace shell
