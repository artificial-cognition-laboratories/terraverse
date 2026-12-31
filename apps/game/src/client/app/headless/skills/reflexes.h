// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/headless/fit.h"
#include "src/client/app/headless/senses/happened.h"
#include "src/client/app/headless/skills/skill.h"

namespace headless {

/*
	What a body does without being told (sprint 210), so it's alive when its mind has thought: `air`, up for breath; `fire`,
	out of what burns it; `flee`, from what threatens it; `fight`, back at what strikes it. Each is off till the mind turns it
	on, and there at all only if its fit says so. One takes the controls from whatever has them, and gives them back when
	it's over: a skill it broke into goes on.
*/
class Reflexes
{
public:
	// Which it may have: a fit's; none, every one. Throws BaseException for one there isn't.
	explicit Reflexes(const std::optional<std::set<std::string>> &may);

	bool any() const { return !m_may.empty(); }
	const std::set<std::string> &may() const { return m_may; }
	const std::set<std::string> &on() const { return m_on; }
	// Throws a Refusal for one it may not have.
	void turn(const std::string &name, bool on);

	struct Acting
	{
		std::optional<skills::Stepped> does; // none: nothing's set one off
		std::optional<Json::Value> said;     // one began, or was over: { reflex, state, outcome? }
	};
	Acting step(const skills::Now &now, const skills::With &with, const Happened &happened);

private:
	struct Kind;
	static const std::vector<Kind> &kinds();

	std::set<std::string> m_may, m_on;
	const Kind *m_is = nullptr; // what's acting
	std::unique_ptr<skills::Skill> m_acts;
	float m_rests = 0; // s till it's set off again: one that couldn't isn't tried every step
};

namespace skills {
// { on: [], off: [] }: which are to be on; answers which are, and which there are.
std::unique_ptr<Skill> reflexes(Args &args, const With &with, const Now &now);
}

} // namespace headless
