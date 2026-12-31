// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/headless/skills/skill.h"
#include <map>
#include <string>

namespace headless::skills {

std::unique_ptr<Skill> pickUp(Args &args, const With &with, const Now &now);

/*
	What lies about picked up, one thing after another: gone to, and taken with all that's round it (F held). Held by what
	drops things and wants them (dig, attack), and pickUp itself.
*/
class PickingUp
{
public:
	struct Opts
	{
		With with;
		v3f round;            // where it looks for them, nodes
		float within;         // how far from there
		std::string only{};   // of this name; "": anything
		float most = 30;      // s it goes on
	};
	explicit PickingUp(Opts o);
	~PickingUp();
	// What to press; none: there's nothing left it can get.
	std::optional<Stepped> step(const Now &now);

private:
	struct State;
	std::unique_ptr<State> m;
};

// What it has more of than it had, as an answer has it: { item: count }.
Json::Value gained(const std::map<std::string, int> &before, const std::map<std::string, int> &now);

} // namespace headless::skills
