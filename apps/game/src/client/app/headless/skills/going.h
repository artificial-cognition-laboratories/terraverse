// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/headless/skills/others.h"
#include "src/client/app/headless/skills/knowledge.h"
#include "src/client/app/headless/skills/skill.h"

namespace headless::skills {

/*
	Somewhere gone to, or someone followed (sprint 209): a navigate::Journey given the body as it is each step, its routes
	planned on the knowledge's thread; and all that can happen to a journey besides: its goal moving or going, a planet's
	seam crossed, dying, being put somewhere else. It always ends with why.
*/
class Going : public Skill
{
public:
	struct Opts
	{
		With with;
		navigate::Able able;
		// where to: the first of these there's a way to, once they're known
		std::future<std::vector<navigate::Goal>> goals{};
		std::string none = "there's nowhere to go"; // why, when there are none
		// or an entity, wherever it is
		std::optional<u16> after{};
		float within = 2;
		bool stays = false;                // following: being there isn't the end
		std::optional<float> seconds{};    // following: for so long
	};
	explicit Going(Opts o) : o(std::move(o)) {}

	Stepped step(const Now &now) override;
	Json::Value progress() const override { return m_said; }
	Json::Value sofar() const override { return m_said; }

private:
	// Its goal moved with who it's after; or why it can't be any more.
	std::optional<Stepped> chase(const Now &now);
	// Its view on who it's after, or on where they were; then, not there, all round.
	navigate::Keys toward(const Others::Other &other, const Now &now) const;
	void set(const navigate::Goal &goal);
	// Whether a place is past the edge of the grid it's in: over a planet's seam.
	bool across(const v3f &at) const;
	Stepped ended(navigate::Journey::Why why, const Now &now);
	Stepped arrived(const Now &now) const;
	void tell(const Now &now);

	Opts o;
	std::vector<navigate::Goal> m_goals;
	size_t m_goal = 0;
	std::optional<navigate::Journey> m_journey;
	std::future<navigate::plan::Route> m_planning;
	bool m_stale = false;  // what's being planned is for a journey that's over
	float m_took = 0;      // s
	v3f m_foot;            // where it is
	float m_unknown = 0;   // s since who it's after was last known of
	float m_unseen = 0;    // s it's been after them without seeing them
	Json::Value m_said{ Json::objectValue };
};

} // namespace headless::skills
