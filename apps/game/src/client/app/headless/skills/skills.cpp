// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/skills.h"
#include "src/client/app/headless/skills/table.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/player/body.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/log.h"
#include <algorithm>

namespace headless {

using namespace skills;

namespace {

constexpr float TELLS = 0.5f; // s between an unfinished skill's progress
constexpr float TRAIL = 12;    // nodes between the places it's been that it keeps
constexpr float JUMPED = 8;   // nodes in a step: not by its legs
constexpr float RAD = 0.01745329f;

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
	m_aware(o.aware),
	m_hands(o.hands),
	m_things(o.things),
	m_told(o.told),
	m_reflexes(o.fit.reflexes)
{
	const auto fits = [&](const Known &k) { return (k.needs != Known::Needs::Memory || o.fit.memory) && (k.needs != Known::Needs::Reflexes || m_reflexes.any()); };
	for (const Known &k : known())
		if ((!o.fit.skills || o.fit.skills->count(k.name)) && fits(k))
			m_has.push_back(&k);
	if (o.fit.skills)
		for (const std::string &name : *o.fit.skills) {
			const auto k = std::find_if(known().begin(), known().end(), [&](const Known &one) { return name == one.name; });
			if (k == known().end())
				throw BaseException("body: there's no skill called " + name);
			if (!fits(*k))
				throw BaseException("body: " + name + " needs " + (k->needs == Known::Needs::Memory ? "memory" : "a reflex") + ", and its fit has none");
		}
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

Json::Value Skills::reflexesSaid()
{
	Json::Value sense;
	sense["channel"] = "/reflexes";
	sense["kind"] = "text";
	sense["format"] = "json";
	sense["schema"]["type"] = "object";
	sense["schema"]["description"] = "It did something without being told: { reflex, state: began or over, outcome? }";
	return sense;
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

Skills::Did Skills::step(float dt, float yaw, float pitch, bool put, const Happened &happened)
{
	Now now = this->now(dt, yaw, pitch, put);

	m_memories.step(dt);
	if (now.player.isDead() && !m_dead)
		m_memories.died(now.state.foot);
	m_dead = now.player.isDead();
	if (m_memories.trail.empty() || (m_memories.trail.back() - now.state.foot).getLength() > TRAIL)
		m_memories.been(now.state.foot);

	std::vector<Asked> asked;
	asked.swap(m_asked);
	for (const Asked &a : asked)
		begin(a, now);

	Did did;
	// a reflex first: while one acts, whatever had the legs waits for them
	const Reflexes::Acting acting = m_reflexes.step(now, with(), happened);
	did.reflex = acting.said;
	const bool taken = acting.does.has_value();
	now.resumed = m_taken && !taken;
	m_taken = taken;
	if (taken)
		did.driven = { .keys = acting.does->keys, .hands = acting.does->hands };
	for (size_t i = 0; i < m_running.size();) {
		Running &r = m_running[i];
		if (taken && r.is->legs) {
			i++;
			continue;
		}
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
			did.driven = { .keys = stepped.keys, .hands = stepped.hands };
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
		std::unique_ptr<Skill> skill = (*is)->make(args, with(), now);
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

With Skills::with()
{
	return { .client = m_client, .knowledge = m_aware.knowledge, .others = m_aware.others, .hands = m_hands, .things = m_things, .told = m_told,
		.memories = m_memories, .reflexes = m_reflexes };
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
		m_aware.moved();
		if (now.crossed)
			m_memories.crossed();
	}
	m_was = foot;
	return now;
}

} // namespace headless
