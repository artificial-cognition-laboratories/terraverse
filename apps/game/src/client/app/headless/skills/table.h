// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Every skill there is, as its manifest declares it (skills.h).
#pragma once

#include "src/client/app/headless/skills/skill.h"
#include <vector>

namespace headless::skills {

struct Known
{
	enum class Needs : u8 { Nothing, Memory, Reflexes }; // of its fit, to be there at all
	const char *name;
	bool legs;    // it moves the body, its hands or its view: one at a time
	float within; // s: the longest it's let take
	const char *describe;
	const char *args, *result; // their JSON Schemas
	std::unique_ptr<Skill> (*make)(Args &args, const With &with, const Now &now); // none: `stop`, which is Skills' own
	Needs needs = Needs::Nothing;
};

const std::vector<Known> &known();

} // namespace headless::skills
