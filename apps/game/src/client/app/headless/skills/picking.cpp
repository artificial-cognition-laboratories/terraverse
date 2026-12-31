// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/picking.h"
#include "src/client/app/headless/skills/cookbook.h"
#include "src/client/app/headless/skills/names.h"
#include "src/client/app/headless/skills/others.h"
#include "src/client/app/headless/skills/reach.h"
#include "src/client/world/objects/localplayer.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/sim/machines/workshop/limits.h"
#include <cmath>

namespace headless::skills {

using namespace navigate;

namespace {

constexpr float SETTLES = 0.3f; // s for the last of it to be in its slots

class Collecting : public Skill
{
public:
	Collecting(const PickingUp::Opts &o) : m_with(o.with), m_picking(o), m_before(Cookbook::has(o.with.things)) {}
	Stepped step(const Now &now) override
	{
		if (std::optional<Stepped> going = m_picking.step(now))
			return *going;
		// (the last of it is on its way into its slots)
		if ((m_over += now.dt) < SETTLES)
			return { .keys = Keys{ .yaw = now.yaw, .pitch = now.pitch }, .hands = Hands::Pressed{} };
		const Json::Value got = gained(m_before, Cookbook::has(m_with.things));
		if (got.empty())
			return failed({ "nothing_there", "there was nothing lying near that it could get to" });
		Json::Value v;
		v["outcome"] = "picked_up";
		v["gained"] = got;
		return finished(v);
	}
	Json::Value sofar() const override
	{
		Json::Value v;
		v["gained"] = gained(m_before, Cookbook::has(m_with.things));
		return v;
	}

private:
	With m_with;
	PickingUp m_picking;
	std::map<std::string, int> m_before;
	float m_over = 0;
};

} // namespace

struct PickingUp::State
{
	Opts o;
	std::set<u16> tried;
	std::optional<u16> after;
	std::unique_ptr<Going> going;
	float took = 0, here = 0, none = 0; // s: at it all, by this one, and with none in sight
	float unseen = 0;                   // s looking at where one was last seen
};

PickingUp::PickingUp(Opts o) : m(std::make_unique<State>(State{ .o = std::move(o), .tried = {}, .after = {}, .going = nullptr })) {}
PickingUp::~PickingUp() = default;

std::optional<Stepped> PickingUp::step(const Now &now)
{
	constexpr float NEAR = 1.5f, WAITS = 0.7f, EACH = 2.5f, SEEN = 1.5f, LOOKS = 1.f; // (dropped::GATHER takes what's within 2 of its feet)
	m->took += now.dt;
	if (m->took > m->o.most || now.player.isDead())
		return std::nullopt;
	const Stepped still{ .keys = Keys{ .yaw = now.yaw, .pitch = 0.9f }, .hands = Hands::Pressed{} };
	const Others::Other *other = m->after ? m->o.with.others.find(*m->after) : nullptr;
	if (m->after && !other) { // taken
		m->after.reset();
		m->going.reset();
	}
	// known of, and not in view: looked for where it was, and left if it isn't there
	const bool stale = m->after && m->o.with.others.ago(*other) > SEEN;
	m->unseen = stale ? m->unseen + now.dt : 0;
	if (stale && !m->going) {
		if (m->unseen > LOOKS) {
			m->tried.insert(*m->after);
			m->after.reset();
			return still;
		}
		return Stepped{ .keys = lookingAt(now, other->at + v3f(0, other->tall / 2, 0)), .hands = Hands::Pressed{} };
	}
	if (!m->after) {
		for (const Others::Other &o : m->o.with.others.near(m->o.round, m->o.within))
			if (o.kind == "item" && !m->tried.count(o.id) && (m->o.only.empty() || names::matches(o.name, m->o.only))) {
				m->after = o.id;
				m->here = 0;
				m->none = 0;
				return still;
			}
		// (what's just been dug takes a moment to fall and be seen)
		return (m->none += now.dt) < WAITS ? std::optional<Stepped>(still) : std::nullopt;
	}
	const float away = std::hypot(other->at.X - now.state.foot.X, other->at.Z - now.state.foot.Z);
	if (away <= NEAR && std::abs(other->at.Y - now.state.foot.Y) < 2) {
		m->going.reset();
		if ((m->here += now.dt) > EACH) {
			m->tried.insert(*m->after); // it can't be had: something it's under, or no room for it
			m->after.reset();
			return still;
		}
		// F held, looking at it: a press on what's beside it would open a door
		const PointedThing &at = m->o.with.hands.at();
		const bool clear = at.type != POINTEDTHING_NODE || !featuresAt(m->o.with, at.node_undersurface).rightclickable;
		return Stepped{ .keys = lookingAt(now, other->at + v3f(0, other->tall / 2, 0)), .hands = Hands::Pressed{ .use = clear && m->here > 0.15f } };
	}
	if (!m->going) {
		std::promise<std::vector<Goal>> goals;
		goals.set_value({ Goal{ .at = other->at, .within = 1, .height = 2.f } });
		m->going = std::make_unique<Going>(Going::Opts{ .with = m->o.with, .able = workshop::limits(9.81f), .goals = goals.get_future() });
	}
	Stepped went = m->going->step(now);
	if (!went.end)
		return went;
	m->going.reset();
	if (went.end->failed) {
		m->tried.insert(*m->after);
		m->after.reset();
	}
	return still;
}

Json::Value gained(const std::map<std::string, int> &before, const std::map<std::string, int> &now)
{
	Json::Value v(Json::objectValue);
	for (const auto &[item, count] : now) {
		const auto was = before.find(item);
		if (const int more = count - (was == before.end() ? 0 : was->second); more > 0)
			v[item] = more;
	}
	return v;
}

std::unique_ptr<Skill> pickUp(Args &args, const With &with, const Now &now)
{
	const std::optional<std::string> what = args.text("what");
	const float within = args.number("within", 1, 32).value_or(8);
	args.done();
	return std::make_unique<Collecting>(PickingUp::Opts{ .with = with, .round = now.state.foot, .within = within, .only = what.value_or(""), .most = 60 });
}

} // namespace headless::skills
