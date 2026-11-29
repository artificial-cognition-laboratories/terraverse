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
	The motion library in the debugger's Body tab: every role in the store (assets/motion), its clips, which is
	active and which is its default. Two verbs:

	  choose   "role/variant": made active at once, for every figure, till the game's closed (defaults are set by
	           hand, in the store's motion.json)
	  discard  "role/variant": its file deleted from the store, and from what plays. Only a source checkout has a
	           store to delete from; a role's default is refused (change the default first)
*/
class MotionBrowser
{
public:
	struct Opts
	{
		Inspectors &inspectors;
		figure::Library &library;
		std::string staged; // the store the game read (its share's copy)
		std::string source; // the checkout's, or "" where there's none (motionSourcePath())
	};
	explicit MotionBrowser(Opts o);
	~MotionBrowser();
	MotionBrowser(const MotionBrowser &) = delete;
	MotionBrowser &operator=(const MotionBrowser &) = delete;

private:
	Json::Value describe() const;
	std::optional<std::string> act(const std::string &control, const Json::Value &value);
	std::optional<std::string> discard(const std::string &role, const std::string &variant);

	Inspectors &m_inspectors;
	figure::Library &m_library;
	std::string m_staged, m_source;
	std::map<std::string, std::string> m_defaults; // each role's, as the store has it
};

} // namespace shell
