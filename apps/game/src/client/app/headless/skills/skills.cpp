// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/skills.h"
#include "src/client/app/headless/skills/asking.h"
#include "src/client/app/headless/skills/moving.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/player/body.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/log.h"
#include <algorithm>

namespace headless {

using namespace skills;

struct Skills::Known
{
	const char *name;
	bool legs;    // it moves the body, or turns its view
	float within; // s: the longest it's let take
	const char *describe;
	const char *args, *result; // their JSON Schemas
	std::unique_ptr<Skill> (*make)(Args &args, const With &with, const Now &now); // none: `stop`, which is Skills' own
};

namespace {

constexpr float TELLS = 0.5f; // s between an unfinished skill's progress
constexpr float EYE = 1.6f;   // over its feet, nodes
constexpr float JUMPED = 8;   // nodes in a step: not by its legs
constexpr float RAD = 0.01745329f;

#define PLACE R"({"type":"array","items":{"type":"number"},"minItems":3,"maxItems":3,"description":"[x, y, z], metres: x east, y north, z up"})"
#define TO R"({"type":"array","items":{"type":"number"},"minItems":2,"maxItems":3,"description":"[x, y, z], metres: x east, y north, z up; or [x, y], at whatever height the ground is"})"
#define OBJECT(properties, required) R"({"type":"object","additionalProperties":false,"properties":{)" properties R"(},"required":[)" required "]}"
#define ANSWER(properties) R"({"type":"object","properties":{)" properties "}}"
#define WENT ANSWER(R"("outcome":{"type":"string","description":"arrived or followed; failing: no_way, stuck, gave_up, no_footing, target_lost, unknown_place, crossed, moved, died, timeout"},"at":)" PLACE \
	R"(,"nearest":)" PLACE R"(,"left":{"type":"number","description":"metres it had to go"},"took":{"type":"number","description":"seconds"})")

const std::vector<Skills::Known> &known()
{
	static const std::vector<Skills::Known> table = {
		{ "self", false, 5, "How you are: your name here, where, which way you face, health, breath, what you hold and carry.",
			OBJECT("", ""), ANSWER(R"("name":{"type":"string"},"at":)" PLACE R"(,"facing":{"type":"string"},"is":{"type":"string"},"health":{"type":"number"},"breath":{"type":"number"},"holding":{"type":"string"},"has":{"type":"array"})"),
			skills::self },
		{ "look", false, 5, "What's round you that you've seen: what you stand on and look at, each kind of block and the nearest of it, and everyone and everything about.",
			OBJECT(R"("within":{"type":"number","minimum":2,"maximum":64,"description":"metres, 24 unless said"})", ""),
			ANSWER(R"("at":)" PLACE R"(,"facing":{"type":"string"},"is":{"type":"string"},"on":{"type":"string"},"looking_at":{"type":"object"},"around":{"type":"array"},"entities":{"type":"array"})"),
			skills::look },
		{ "find", false, 5, "The nearest you know of something: a block's name (core:stone), words of one (oak log), tag:<tag>, or a creature or item by name. Empty lists: you've seen none yet.",
			OBJECT(R"("what":{"type":"string"},"within":{"type":"number","minimum":1,"maximum":256,"description":"metres, 128 unless said"},"count":{"type":"integer","minimum":1,"maximum":24,"description":"5 unless said"})", R"("what")"),
			ANSWER(R"("blocks":{"type":"array"},"entities":{"type":"array"})"), skills::find },
		{ "entities", false, 5, "Every player, creature, dropped item and machine you know of, from the nearest: its id is what goTo, follow and lookAt take.",
			OBJECT(R"("within":{"type":"number","minimum":1,"maximum":64},"kind":{"enum":["player","creature","item","machine","block","thing"]},"name":{"type":"string"})", ""),
			ANSWER(R"("entities":{"type":"array"},"count":{"type":"integer"})"), skills::entities },
		{ "goTo", true, 1800, "Go somewhere on foot: round, over, up, through doors and across water, finding the way as you see it. One of at, entity or what.",
			OBJECT(R"("at":)" TO R"(,"entity":{"type":"integer"},"what":{"type":"string","description":"a block, as find takes it: the nearest known"},"within":{"type":"number","minimum":0.5,"maximum":64,"description":"how near is there, metres"})", ""),
			WENT, skills::goTo },
		{ "follow", true, 3600, "Keep near someone or something that moves, till stopped, or for some seconds.",
			OBJECT(R"("entity":{"type":"integer"},"within":{"type":"number","minimum":1,"maximum":32,"description":"metres, 3 unless said"},"seconds":{"type":"number","minimum":1,"maximum":3600})", R"("entity")"),
			WENT, skills::follow },
		{ "lookAt", true, 5, "Turn your view to a place or an entity.",
			OBJECT(R"("at":)" PLACE R"(,"entity":{"type":"integer"})", ""),
			ANSWER(R"("facing":{"type":"string"},"away":{"type":"number"})"), skills::lookAt },
		{ "stop", false, 1, "Stop: whatever you were doing with your legs is let go.", OBJECT("", ""), ANSWER(R"("stopped":{"type":"string","description":"what was let go, if anything was"})"), nullptr },
	};
	return table;
}

Json::Value parsed(const char *json)
{
	Json::Value v;
	std::string why;
	const std::string text = json;
	const std::unique_ptr<Json::CharReader> reader(Json::CharReaderBuilder().newCharReader());
	if (!reader->parse(text.data(), text.data() + text.size(), &v, &why))
		throw BaseException("body: a skill's schema isn't JSON: " + why);
	return v;
}

Json::Value resultOf(const Refusal &r)
{
	Json::Value v = r.more;
	v["outcome"] = r.code;
	return v;
}

} // namespace

Skills::Skills(Opts o) :
	m_client(o.client),
	m_knowledge({ .client = o.client, .knows = o.fit.knows }),
	m_others({ .client = o.client, .knowledge = m_knowledge })
{
	for (const Known &k : known())
		if (!o.fit.skills || o.fit.skills->count(k.name))
			m_has.push_back(&k);
	if (o.fit.skills && m_has.size() != o.fit.skills->size())
		for (const std::string &name : *o.fit.skills)
			if (std::none_of(known().begin(), known().end(), [&](const Known &k) { return name == k.name; }))
				throw BaseException("body: there's no skill called " + name);
}

Json::Value Skills::declared() const
{
	Json::Value list(Json::arrayValue);
	for (const Known *k : m_has) {
		Json::Value skill;
		skill["name"] = k->name;
		skill["describe"] = k->describe;
		skill["args"] = parsed(k->args);
		skill["result"] = parsed(k->result);
		skill["cancellable"] = true;
		skill["within"] = (Json::UInt64)(k->within * 1000);
		list.append(skill);
	}
	return list;
}

void Skills::ask(const std::string &id, const std::string &name, const Json::Value &args) { m_asked.push_back({ .id = id, .name = name, .args = args }); }

void Skills::cancel(const std::string &id)
{
	// (one asked for and let go in the same step never began)
	if (std::erase_if(m_asked, [&](const Asked &a) { return a.id == id; }))
		return end(id, "cancelled", Json::objectValue);
	for (auto r = m_running.begin(); r != m_running.end(); ++r)
		if (r->id == id) {
			const Json::Value sofar = r->skill->sofar();
			m_running.erase(r);
			return end(id, "cancelled", sofar);
		}
	// (one that's just ended: its result is on its way)
}

void Skills::takeOver() { letGo("taken_over", "you took the controls yourself"); }

void Skills::letGo(const std::string &outcome, const std::string &why)
{
	for (auto r = m_running.begin(); r != m_running.end(); ++r)
		if (r->is->legs) {
			Json::Value result = r->skill->sofar();
			result["outcome"] = outcome;
			const std::string id = r->id;
			m_running.erase(r);
			return end(id, "cancelled", result, why);
		}
}

Skills::Did Skills::step(float dt, float yaw, float pitch, bool put)
{
	const Now now = this->now(dt, yaw, pitch, put);
	const navigate::Sight::Eye eye{ .at = now.state.foot + v3f(0, EYE, 0), .yaw = now.yaw, .pitch = now.pitch };
	m_knowledge.step(eye, now.state.foot);
	m_others.step(eye, dt);

	std::vector<Asked> asked;
	asked.swap(m_asked);
	for (const Asked &a : asked)
		begin(a, now);

	Did did;
	for (size_t i = 0; i < m_running.size();) {
		Running &r = m_running[i];
		r.took += dt;
		Stepped stepped;
		try {
			stepped = r.took > r.is->within ? failed({ "timeout", "it took longer than " + std::to_string((int)r.is->within) + " s", r.skill->sofar() }) : r.skill->step(now);
		} catch (const std::exception &e) { // a bug of ours, or the ground's thread's: the mind's told, and so are we
			errorstream << "body: " << r.is->name << " broke: " << e.what() << std::endl;
			stepped = failed({ "broken", std::string("it broke: ") + e.what() });
		}
		if (stepped.end) {
			const std::string id = r.id;
			m_running.erase(m_running.begin() + i);
			if (stepped.end->failed)
				end(id, "failed", resultOf(*stepped.end->failed), stepped.end->failed->why);
			else
				end(id, "succeeded", stepped.end->result);
			continue;
		}
		if (r.is->legs)
			did.keys = stepped.keys;
		if ((r.told += dt) >= TELLS) {
			r.told = 0;
			if (const Json::Value going = r.skill->progress(); !going.isNull()) {
				Json::Value v;
				v["id"] = r.id;
				v["state"] = "running";
				v["progress"] = going;
				m_said.push_back(v);
			}
		}
		i++;
	}
	did.said.swap(m_said);
	const bool deep = now.state.swimming && (!now.state.ground || now.player.getBreath() < PLAYER_MAX_BREATH_DEFAULT); // (not standing in a puddle)
	did.floats = deep && std::any_of(m_has.begin(), m_has.end(), [](const Known *k) { return k->legs; });
	return did;
}

void Skills::begin(const Asked &a, const Now &now)
{
	try {
		if (std::any_of(m_running.begin(), m_running.end(), [&](const Running &r) { return r.id == a.id; }))
			throw Refusal{ "bad_id", "something with that id is still going" };
		const auto is = std::find_if(m_has.begin(), m_has.end(), [&](const Known *k) { return a.name == k->name; });
		if (is == m_has.end())
			throw Refusal{ "unknown_skill", "this body has no skill called " + a.name };
		Args args(a.args);
		if (!(*is)->make) {
			args.done();
			Json::Value v(Json::objectValue);
			for (const Running &r : m_running)
				if (r.is->legs)
					v["stopped"] = r.is->name;
			letGo("stopped", "it was told to stop");
			return end(a.id, "succeeded", v);
		}
		// made first: a request that's refused takes nothing from what's going
		std::unique_ptr<Skill> skill = (*is)->make(args, { .client = m_client, .knowledge = m_knowledge, .others = m_others }, now);
		if ((*is)->legs)
			letGo("replaced", std::string((*is)->name) + " took over");
		m_running.push_back({ .id = a.id, .is = *is, .skill = std::move(skill) });
	} catch (const Refusal &no) {
		end(a.id, "failed", resultOf(no), no.why);
	}
}

void Skills::end(const std::string &id, const char *state, Json::Value result, const std::string &error)
{
	Json::Value v;
	v["id"] = id;
	v["state"] = state;
	v["result"] = std::move(result);
	if (!error.empty())
		v["error"] = error;
	m_said.push_back(v);
}

Now Skills::now(float dt, float yaw, float pitch, bool put)
{
	LocalPlayer &p = *m_client.getEnv().getLocalPlayer();
	const v3f foot = p.getPosition() / BS;
	Now now{ .player = p,
		.state = { .foot = foot, .velocity = p.getSpeed() / BS, .ground = p.touching_ground, .climbing = p.is_climbing, .swimming = p.in_liquid,
			.busy = m_client.getBody().busy(), .yaw = yaw * RAD },
		.yaw = yaw * RAD, .pitch = pitch * RAD, .dt = dt };
	if (m_was && (foot - *m_was).getLength() > JUMPED) {
		now.put = put;
		if (!put) // over a seam of its planet
			now.crossed = *m_was;
		m_knowledge.moved();
		m_others.moved();
	}
	m_was = foot;
	return now;
}

} // namespace headless
