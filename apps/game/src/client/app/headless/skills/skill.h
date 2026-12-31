// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// One asking of a skill, from its request to its result, and what every skill has to work with.
#pragma once

#include "library/universe/entities/navigate/navigate.h"
#include "src/client/app/headless/hands/hands.h"
#include "src/client/app/headless/place.h"
#include <json/json.h>
#include <memory>
#include <optional>
#include <string>

class Client;
class LocalPlayer;
class UiValues;

namespace headless {

class Knowledge;
class Memories;
class Others;
class Reflexes;
class Things;

namespace skills {

/*
	Why something didn't happen: a code a program can branch on, a sentence a model can act on, and what would help
	(the nearest it could get, names like the one asked for). Thrown while a request's being read; returned after.
*/
struct Refusal
{
	std::string code, why;
	Json::Value more{ Json::objectValue };
};

// The body as it is this step.
struct Now
{
	LocalPlayer &player;
	navigate::State state;
	float yaw, pitch; // radians, the engine's
	float dt;         // s
	std::optional<v3f> crossed; // it was here, and has just crossed into another grid of its planet
	bool put = false;           // it's been put somewhere else: a teleport, a respawn
	bool resumed = false;       // a reflex had the controls, and it has them again: what's in its hand may have changed
};

struct With
{
	Client &client;
	Knowledge &knowledge;
	const Others &others;
	const Hands &hands; // to look with; what they press is in a skill's Stepped
	Things &things;
	const UiValues &told;
	Memories &memories;
	Reflexes &reflexes;
};

struct Ended
{
	std::optional<Refusal> failed{}; // none: it's done, and `result` is the answer
	Json::Value result{ Json::objectValue };
};

struct Stepped
{
	std::optional<navigate::Keys> keys{}; // what it presses, of a skill with the legs
	std::optional<Ended> end{};
	std::optional<Hands::Pressed> hands{}; // and with its hands
};

class Skill
{
public:
	virtual ~Skill() = default;
	virtual Stepped step(const Now &now) = 0;
	// How it's going, for one that takes a while; null for one that has nothing to say.
	virtual Json::Value progress() const { return Json::nullValue; }
	// Where it had got to, let go of before it was done.
	virtual Json::Value sofar() const { return Json::Value(Json::objectValue); }
};

/*
	A request's args, read once: each asked for by name, and what nothing asked for refused at the end (`done`), so a
	misspelt one is said rather than ignored.
*/
class Args
{
public:
	explicit Args(const Json::Value &args);
	bool has(const char *name) const { return m_args.isMember(name) && !m_args[name].isNull(); }
	std::optional<float> number(const char *name, float low, float high);
	std::optional<std::string> text(const char *name);
	std::optional<bool> flag(const char *name);
	std::vector<std::string> texts(const char *name); // a list of them; empty when it's not said
	// [x, y, z] in the world place, or [x, y] where a height may be left out; the engine's axes, its height none.
	struct At { v3f at; bool high; };
	std::optional<At> at(const char *name, bool flat);
	void done() const;

private:
	Json::Value m_args;
	std::vector<std::string> m_asked;
};

// Nothing done, looking where it looks: what a skill answers while it waits.
inline Stepped idle(const Now &now) { return { .keys = navigate::Keys{ .yaw = now.yaw, .pitch = now.pitch }, .hands = Hands::Pressed{} }; }
inline Stepped finished(Json::Value result) { return { .end = Ended{ .result = std::move(result) } }; }
inline Stepped failed(Refusal why) { return { .end = Ended{ .failed = std::move(why) } }; }
// A skill whose answer's had already: what was asked needed nothing worked out.
std::unique_ptr<Skill> answered(Json::Value answer);
// Which way something is from here, in words: "north-east, up".
std::string wayTo(const v3f &from, const v3f &to);

} // namespace skills

} // namespace headless
