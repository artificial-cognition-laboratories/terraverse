// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/headless/aware.h"
#include "src/client/app/headless/memories.h"
#include "src/client/app/headless/motor.h"
#include "src/client/app/headless/skills/reflexes.h"
#include "src/client/app/headless/skills/skill.h"
#include <vector>

namespace headless {

namespace skills { struct Known; }

/*
	What a body can be asked to do, whole (axon.body/1's skills; sprint 209): goTo, look, find and the rest, those its fit
	gives it. A request is answered once, by its id: done, failed with a code and why, or cancelled; one that takes a while
	says how it's going, twice a second. The table in table.cpp is what there is: the manifest, reading a request and
	doing it all come from it.

	One skill at a time has the legs. Another that wants them, `stop`, or the mind's own hand on /legs or /look takes them
	from it. Those that only answer run beside anything. A reflex (Reflexes) takes them for as long as it acts, and what had
	them waits.

	Threads: the body's; what's worked out is on Knowledge's.
*/
class Skills
{
public:
	struct Opts
	{
		Client &client;
		const Fit &fit;
		Aware &aware;
		const Hands &hands;
		Things &things;
		const UiValues &told;
	};
	// Throws BaseException for a skill that isn't one.
	explicit Skills(Opts o);

	// As the manifest declares them.
	Json::Value declared() const;
	// Whether it has any reflexes to say of; and the sense that does: one began, or was over.
	bool reflexes() const { return m_reflexes.any(); }
	static Json::Value reflexesSaid();
	void ask(const std::string &id, const std::string &name, const Json::Value &args);
	void cancel(const std::string &id);
	// The mind's driving itself: whatever has the legs is let go.
	void takeOver();
	struct Did
	{
		std::vector<Json::Value> said;      // { id, state, progress?, result?, error? }
		Driven driven;                      // what a skill or a reflex presses, when one has the legs
		std::optional<Json::Value> reflex;  // one began, or was over
	};
	// A step of `dt` (s), looking `yaw` and `pitch` (degrees, the engine's); `put`: the server's moved it since the last.
	Did step(float dt, float yaw, float pitch, bool put, const Happened &happened);

private:
	struct Asked
	{
		std::string id, name;
		Json::Value args;
	};
	struct Running
	{
		std::string id;
		const skills::Known *is;
		std::unique_ptr<skills::Skill> skill;
		float took = 0, told = 0; // s: since it began, and since it last said how it's going
	};
	skills::With with();
	skills::Now now(float dt, float yaw, float pitch, bool put);
	void begin(const Asked &asked, const skills::Now &now);
	void end(const std::string &id, const char *state, Json::Value result, const std::string &error = "");
	// Whatever has the legs, ended for this reason.
	void letGo(const std::string &outcome, const std::string &why);

	Client &m_client;
	std::vector<const skills::Known *> m_has;
	Aware &m_aware;
	const Hands &m_hands;
	Things &m_things;
	const UiValues &m_told;
	Memories m_memories;
	Reflexes m_reflexes;
	bool m_taken = false, m_dead = false; // a reflex had the controls last step; it was dead
	std::vector<Asked> m_asked;
	std::vector<Running> m_running;
	std::vector<Json::Value> m_said;
	std::optional<v3f> m_was; // its feet last step
};

} // namespace headless
