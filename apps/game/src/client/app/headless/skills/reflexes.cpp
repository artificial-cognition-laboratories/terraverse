// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/reflexes.h"
#include "src/client/app/headless/skills/fighting.h"
#include "src/client/app/headless/skills/others.h"
#include "src/client/world/objects/localplayer.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/runtime/sim/machines/workshop/limits.h"
#include <algorithm>

namespace headless {

using namespace skills;
using navigate::Keys;

namespace {

constexpr float RESTS = 1;     // s
constexpr int SHORT = PLAYER_MAX_BREATH_DEFAULT / 2; // of breath
constexpr float NEARS = 9;     // nodes: a threat this near is run from
constexpr float STRUCK = 6;    // nodes: what struck it is near

// Up, and kept up, till it has its breath and somewhere to stand, or a skill's seeing to it.
class Rising : public Skill
{
public:
	Stepped step(const Now &now) override
	{
		const bool deep = now.state.swimming && !now.state.ground;
		if (!deep && now.player.getBreath() >= PLAYER_MAX_BREATH_DEFAULT)
			return finished(Json::objectValue);
		return { .keys = Keys{ .jump = true, .yaw = now.yaw, .pitch = now.pitch } };
	}
};

// Away from where it's being hurt, by whatever way there is.
class Leaving : public Skill
{
public:
	explicit Leaving(const With &with) : m_with(with) {}
	Stepped step(const Now &now) override
	{
		if (!m_going)
			m_going = std::make_unique<Going>(Going::Opts{ .with = m_with, .able = workshop::limits(9.81f),
				.goals = m_with.knowledge.ask([foot = now.state.foot](const Knowledge::Ground &) {
					std::vector<navigate::Goal> goals;
					for (int i = 0; i < 8; i++)
						goals.push_back({ .at = foot + v3f(std::cos(i * 0.7854f), 0, std::sin(i * 0.7854f)) * 5, .within = 1.5f, .height = 3.f });
					return goals;
				}) });
		return m_going->step(now);
	}

private:
	With m_with;
	std::unique_ptr<Going> m_going;
};

} // namespace

// In order: the first that's set off acts, and one above it breaks into it.
struct Reflexes::Kind
{
	const char *name;
	std::unique_ptr<Skill> (*sets)(const Now &now, const With &with, const Happened &happened);
};

const std::vector<Reflexes::Kind> &Reflexes::kinds()
{
	static const std::vector<Kind> table = {
		{ "air", [](const Now &now, const With &, const Happened &) -> std::unique_ptr<Skill> {
			// (a skill that swims keeps itself up, its head going under now and then: only when its breath's really going)
			return now.state.swimming && now.player.getBreath() <= SHORT ? std::make_unique<Rising>() : nullptr;
		} },
		{ "fire", [](const Now &, const With &with, const Happened &happened) -> std::unique_ptr<Skill> {
			const bool burnt = std::any_of(happened.hurts.begin(), happened.hurts.end(), [](const damage::Suffered &h) { return h.how == "touched"; });
			return burnt ? std::make_unique<Leaving>(with) : nullptr;
		} },
		{ "flee", [](const Now &now, const With &with, const Happened &) -> std::unique_ptr<Skill> {
			return threatTo(with, now.state.foot, NEARS) ? std::make_unique<Fleeing>(Fleeing::Opts{ .with = with, .clear = 20, .most = 30 }) : nullptr;
		} },
		{ "fight", [](const Now &now, const With &with, const Happened &happened) -> std::unique_ptr<Skill> {
			for (const damage::Suffered &h : happened.hurts)
				if (h.by && with.others.find(h.by) && with.others.find(h.by)->kind == "creature")
					return std::make_unique<Fighting>(Fighting::Opts{ .with = with, .whom = h.by });
			const std::optional<u16> near = threatTo(with, now.state.foot, STRUCK);
			return near ? std::make_unique<Fighting>(Fighting::Opts{ .with = with, .whom = *near }) : nullptr;
		} },
	};
	return table;
}

Reflexes::Reflexes(const std::optional<std::set<std::string>> &may)
{
	for (const Kind &k : kinds())
		if (!may || may->count(k.name))
			m_may.insert(k.name);
	if (may)
		for (const std::string &name : *may)
			if (!m_may.count(name))
				throw BaseException("body: there's no reflex called " + name);
}

void Reflexes::turn(const std::string &name, bool on)
{
	if (!m_may.count(name)) {
		Refusal no{ "unknown_reflex", "this body has no reflex called " + name };
		for (const std::string &one : m_may)
			no.more["has"].append(one);
		throw no;
	}
	if (on)
		m_on.insert(name);
	else
		m_on.erase(name);
}

Reflexes::Acting Reflexes::step(const Now &now, const With &with, const Happened &happened)
{
	Acting out;
	const auto said = [](const Kind &k, const char *state) {
		Json::Value v;
		v["reflex"] = k.name;
		v["state"] = state;
		return v;
	};
	m_rests = std::max(m_rests - now.dt, 0.f);
	if (now.player.isDead()) {
		m_acts.reset();
		m_is = nullptr;
		return out;
	}
	if (m_is && !m_on.count(m_is->name)) { // turned off as it went
		out.said = said(*m_is, "over");
		m_acts.reset();
		m_is = nullptr;
		return out;
	}
	for (const Kind &k : kinds()) {
		if (&k == m_is)
			break; // (nothing above it's been set off)
		if (!m_on.count(k.name) || (!m_is && m_rests > 0))
			continue;
		if (std::unique_ptr<Skill> acts = k.sets(now, with, happened)) {
			m_acts = std::move(acts);
			m_is = &k;
			out.said = said(k, "began");
			break;
		}
	}
	if (!m_is)
		return out;
	Stepped stepped = m_acts->step(now);
	if (stepped.end) {
		out.said = said(*m_is, "over");
		if (stepped.end->failed) {
			(*out.said)["outcome"] = stepped.end->failed->code;
			m_rests = RESTS;
		} else if (stepped.end->result.isMember("outcome")) {
			(*out.said)["outcome"] = stepped.end->result["outcome"];
		}
		m_acts.reset();
		m_is = nullptr;
		return out;
	}
	if (!stepped.hands)
		stepped.hands = Hands::Pressed{}; // (whatever the skill it broke into was pressing)
	out.does = std::move(stepped);
	return out;
}

namespace skills {

std::unique_ptr<Skill> reflexes(Args &args, const With &with, const Now &)
{
	const std::vector<std::string> on = args.texts("on"), off = args.texts("off");
	args.done();
	Reflexes &r = with.reflexes;
	for (const std::string &name : on)
		r.turn(name, true);
	for (const std::string &name : off)
		r.turn(name, false);
	Json::Value v;
	v["on"] = v["off"] = Json::Value(Json::arrayValue);
	for (const std::string &name : r.may())
		v[r.on().count(name) ? "on" : "off"].append(name);
	return answered(v);
}

} // namespace skills

} // namespace headless
