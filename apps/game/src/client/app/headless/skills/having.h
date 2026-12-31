// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The skills about what it has (sprint 210): in its hand, in a chest, out of a grid or an oven.
#pragma once

#include "src/client/app/headless/hands/things.h"
#include "src/client/app/headless/skills/reach.h"
#include "src/client/app/headless/skills/skill.h"

namespace headless::skills {

// Each reads its args, throwing a Refusal for ones it can't take.
std::unique_ptr<Skill> equip(Args &args, const With &with, const Now &now);
std::unique_ptr<Skill> drop(Args &args, const With &with, const Now &now);
std::unique_ptr<Skill> consume(Args &args, const With &with, const Now &now);
std::unique_ptr<Skill> take(Args &args, const With &with, const Now &now);
std::unique_ptr<Skill> put(Args &args, const With &with, const Now &now);
std::unique_ptr<Skill> recipes(Args &args, const With &with, const Now &now); // making.cpp
std::unique_ptr<Skill> craft(Args &args, const With &with, const Now &now);
std::unique_ptr<Skill> smelt(Args &args, const With &with, const Now &now); // smelting.cpp

/*
	A station opened: the one it has open, if that's the one; or gone to and used. Held by what works at one.
*/
class Opening
{
public:
	// `which`: none, whichever's open already. `kinds`: what it must be ("crafting", "storage", "kiln", "furnace").
	Opening(const With &with, std::unique_ptr<Which> which, std::vector<std::string> kinds) :
		m_with(with), m_which(std::move(which)), m_kinds(std::move(kinds)) {}
	// What to press, or why it can't; none: it's open, and its things are known.
	std::optional<Stepped> step(const Now &now);
	std::optional<v3s16> at() const { return m_at; }

private:
	bool right(const Things::Station &open) const;

	With m_with;
	std::unique_ptr<Which> m_which;
	std::vector<std::string> m_kinds;
	std::optional<v3s16> m_at;
	std::optional<Reach> m_reach;
	float m_asked = 0; // s since it was used
};

// The blocks of this world that are stations of these kinds.
std::vector<u16> stationsOf(Client &client, const std::vector<std::string> &kinds);

} // namespace headless::skills
