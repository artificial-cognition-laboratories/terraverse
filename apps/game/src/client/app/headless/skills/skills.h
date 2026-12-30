// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/headless/skills/others.h"
#include "src/client/app/headless/skills/skill.h"
#include <vector>

namespace headless {

/*
	What a body can be asked to do, whole (axon.body/1's skills; sprint 209): goTo, look, find and the rest, those its fit
	gives it. A request is answered once, by its id: done, failed with a code and why, or cancelled; one that takes a while
	says how it's going, twice a second. The table in skills.cpp is what there is: the manifest, reading a request and
	doing it all come from it.

	One skill at a time has the legs. Another that wants them, `stop`, or the mind's own hand on /legs or /look takes them
	from it. Those that only answer run beside anything.

	Threads: the body's; what's worked out is on Knowledge's.
*/
class Skills
{
public:
	struct Opts
	{
		Client &client;
		const Fit &fit;
	};
	// Throws BaseException for a skill that isn't one.
	explicit Skills(Opts o);

	// As the manifest declares them.
	Json::Value declared() const;
	void ask(const std::string &id, const std::string &name, const Json::Value &args);
	void cancel(const std::string &id);
	// The mind's driving itself: whatever has the legs is let go.
	void takeOver();
	// Someone said something, and it heard: it knows where from.
	void spoke(const std::string &player) { m_others.spoke(player); }

	struct Did
	{
		std::vector<Json::Value> said;      // { id, state, progress?, result?, error? }
		std::optional<navigate::Keys> keys; // the legs', when a skill has them
		// Out of its depth, in a body that goes by skills: with nobody using its legs, it keeps itself up, so it doesn't
		// drown while its mind thinks.
		bool floats = false;
	};
	// A step of `dt` (s), looking `yaw` and `pitch` (degrees, the engine's); `put`: the server's moved it since the last.
	Did step(float dt, float yaw, float pitch, bool put);

	struct Known;

private:
	struct Asked
	{
		std::string id, name;
		Json::Value args;
	};
	struct Running
	{
		std::string id;
		const Known *is;
		std::unique_ptr<skills::Skill> skill;
		float took = 0, told = 0; // s: since it began, and since it last said how it's going
	};
	skills::Now now(float dt, float yaw, float pitch, bool put);
	void begin(const Asked &asked, const skills::Now &now);
	void end(const std::string &id, const char *state, Json::Value result, const std::string &error = "");
	// Whatever has the legs, ended for this reason.
	void letGo(const std::string &outcome, const std::string &why);

	Client &m_client;
	std::vector<const Known *> m_has;
	Knowledge m_knowledge;
	Others m_others;
	std::vector<Asked> m_asked;
	std::vector<Running> m_running;
	std::vector<Json::Value> m_said;
	std::optional<v3f> m_was; // its feet last step
};

} // namespace headless
