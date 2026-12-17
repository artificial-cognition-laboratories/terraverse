// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include <functional>
#include <json/json.h>
#include <map>
#include <optional>
#include <string>

namespace shell {

/*
	What the debugger's World and Body tabs show of the game's systems while they run:
	each says what it is now (stats, and controls with their values, as the
	page draws them: InspectorState in bridge/types.ts) and is told when a
	control's used. A system adds itself while it's there and removes itself
	as it goes.
*/
class Inspectors
{
public:
	struct Inspector
	{
		std::function<Json::Value()> describe;
		// A control used: why not, if it can't be (a refusal, shown on the page), or nothing
		std::function<std::optional<std::string>(const std::string &control, const Json::Value &value)> act;
		std::string tab = "world"; // the debugger tab that shows it: "world", or "body" (the figure and its moves)
	};

	void add(const std::string &name, Inspector inspector);
	void remove(const std::string &name);
	// The description of each one a tab shows ("world", "body"), by name
	Json::Value describe(const std::string &tab) const;
	// A control used, from the page: { name, control, value }. refused: no such one.
	void act(const Json::Value &intent);

private:
	struct Kept
	{
		Inspector inspector;
		u32 zone; // its describing, as the trace names it ("Inspect: water")
	};
	std::map<std::string, Kept> m_inspectors;
};

} // namespace shell
