// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/headless/skills/skill.h"
#include <string>

namespace headless::skills {

/*
	A block put where the way needs one (navigate::works): ahead, to be got up on; under itself, as it jumps; or past the
	edge it stands on, leaning out over it with its back to the fall. Held by what steps it, as Reach is.
*/
class Filling
{
public:
	Filling(const With &with, std::string item, const navigate::works::Work &work);

	// What to press, or why it can't be; none: it's there, and so is the body.
	std::optional<Stepped> step(const Now &now);

private:
	Stepped edged(const Now &now); // Beside
	Stepped risen(const Now &now); // Under

	With m_with;
	std::string m_item;
	navigate::works::Work m_work;
	std::unique_ptr<Skill> m_ahead;
	bool m_held = false;
	float m_took = 0, m_since = 0; // s: at it, and since it was there
};

} // namespace headless::skills
