// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The skills that keep it alive (sprint 210): fight what's there, run from it, watch over someone.
#pragma once

#include "src/client/app/headless/skills/going.h"
#include "src/client/app/headless/skills/shooting.h"
#include "src/client/app/headless/skills/skill.h"

namespace headless::skills {

// Each reads its args, throwing a Refusal for ones it can't take.
std::unique_ptr<Skill> attack(Args &args, const With &with, const Now &now);
std::unique_ptr<Skill> flee(Args &args, const With &with, const Now &now);
std::unique_ptr<Skill> guard(Args &args, const With &with, const Now &now);

// How far off a hostile creature is a threat, nodes.
constexpr float THREATENS = 16;
// The nearest threat to a place, seen in the last few seconds; none: there's none.
std::optional<u16> threatTo(const With &with, const v3f &at, float within);

/*
	One thing fought till it's dead: gone after, faced, struck as often as the weapon lands, and kept at the weapon's length;
	or shot, from as far off as its gun is good for, while there's a round for it.
	It takes up the best it has to fight with first. Held by attack and guard, and by the reflex that fights back.
*/
class Fighting : public Skill
{
public:
	struct Opts
	{
		With with;
		u16 whom;
		float stops_below = 0; // of its own health, 0–20: then it's let be
	};
	explicit Fighting(Opts opts) : o(std::move(opts)), m_shooting(o.with) {}
	Stepped step(const Now &now) override;
	Json::Value progress() const override { return sofar(); }
	Json::Value sofar() const override;

private:
	std::optional<Refusal> arm();
	// Gone after, to within so far of them, while there's still that to go.
	Stepped nearer(const Now &now, const v3f &middle, float within);
	Stepped shoot(const Now &now, const Others::Other &other, const v3f &middle);

	Opts o;
	Shooting m_shooting;
	std::string m_name;
	v3f m_last;                     // where it was last seen, nodes
	std::unique_ptr<Going> m_going;
	bool m_armed = false, m_guards = false;
	bool m_gun = false;             // what it took up was a gun
	float m_taking = 0;             // s till that's surely in its hand
	int m_health = -1;              // the other's, last known
	int m_struck = 0;               // times it lost some
	float m_gone = 0;               // s since it was last there
};

/*
	Somewhere away from what threatens it: run to, and further, till nothing's near. Held by flee and the reflex that runs.
*/
class Fleeing : public Skill
{
public:
	struct Opts
	{
		With with;
		float clear = 24;           // nodes from the nearest
		float most = 60;            // s
		std::optional<u16> from{};  // of this one alone; none: whatever's hostile
	};
	explicit Fleeing(Opts o) : o(std::move(o)) {}
	Stepped step(const Now &now) override;

private:
	std::optional<v3f> nearest(const v3f &foot) const;

	Opts o;
	std::unique_ptr<Going> m_going;
	float m_took = 0; // s
	int m_tries = 0;
};

} // namespace headless::skills
