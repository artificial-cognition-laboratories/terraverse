// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/moving.h"
#include "src/client/app/headless/memories.h"
#include "src/client/app/headless/skills/cutting.h"
#include "src/client/app/headless/skills/going.h"
#include "src/client/app/headless/skills/names.h"
#include "src/client/app/headless/skills/others.h"
#include "src/client/world/session/client.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/sim/machines/workshop/limits.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace headless::skills {

using namespace navigate;

namespace {

constexpr float EYE = 1.6f; // over its feet, nodes
// The furthest it's sent, nodes: past it, a journey is a plan of the mind's own.
constexpr float FURTHEST = 4000;
// How near a block or an entity it stops, unless told: near enough to reach it.
constexpr float BLOCK_NEAR = 2, BLOCK_HIGH = 3.5f, ENTITY_NEAR = 2;

const Others::Other &entityOf(float id, const With &with)
{
	const Others::Other *o = with.others.find((u16)id);
	if (!o)
		throw Refusal{ "unknown_entity", "it knows of no entity " + std::to_string((int)id) + ": entities says which it does" };
	return *o;
}

Cuts cutsOf(const std::vector<std::string> &may)
{
	Cuts cuts;
	for (const std::string &m : may) {
		if (m != "dig" && m != "build")
			throw Refusal{ "bad_args", "may is a list of dig and build: not " + m };
		(m == "dig" ? cuts.digs : cuts.builds) = true;
	}
	return cuts;
}

// Its view turned to something, and held there till it is.
class Looking : public Skill
{
public:
	explicit Looking(v3f at) : m_at(at) {}
	Stepped step(const Now &now) override
	{
		const v3f way = m_at - (now.state.foot + v3f(0, EYE, 0));
		Keys keys;
		keys.yaw = std::hypot(way.X, way.Z) < 1e-3f ? now.yaw : std::atan2(-way.X, way.Z);
		keys.pitch = -std::atan2(way.Y, std::hypot(way.X, way.Z));
		constexpr float THERE = 0.02f; // rad
		if (std::abs(std::remainder(keys.yaw - now.yaw, 2 * std::numbers::pi_v<float>)) > THERE || std::abs(keys.pitch - now.pitch) > THERE)
			return { .keys = keys };
		Json::Value v;
		v["facing"] = wayTo(now.state.foot, m_at);
		v["away"] = place::round(way.getLength());
		return finished(v);
	}

private:
	v3f m_at;
};

} // namespace

std::unique_ptr<Skill> goTo(Args &args, const With &with, const Now &now)
{
	std::optional<Args::At> at = args.at("at", true);
	const std::optional<float> entity = args.number("entity", 0, 65535);
	const std::optional<std::string> what = args.text("what");
	const std::optional<std::string> named = args.text("place");
	const std::optional<float> within = args.number("within", 0.5f, 64);
	const Cuts cuts = cutsOf(args.texts("may"));
	args.done();
	if (entity && (cuts.digs || cuts.builds))
		throw Refusal{ "bad_args", "may goes with somewhere that stays where it is: not with entity" };
	if (!!at + !!entity + !!what + !!named != 1)
		throw Refusal{ "bad_args", "goTo needs one of: at (a place), entity (an id entities gave), what (a block's name, the nearest it knows of), or place (a name it remembers)" };
	if (named) {
		const Memories::Place *p = with.memories.find(*named);
		if (!p)
			throw Refusal{ "unknown_place", "it remembers nowhere called " + *named + ": places says what it does" };
		at = Args::At{ p->at, true };
	}
	Going::Opts o{ .with = with, .able = workshop::limits(9.81f) };
	if (at) {
		if (std::hypot(at->at.X - now.state.foot.X, at->at.Z - now.state.foot.Z) > FURTHEST)
			throw Refusal{ "too_far", "that's over " + std::to_string((int)FURTHEST) + " m away: go there in parts" };
		o.goals = with.knowledge.ask([at = *at, within](const Knowledge::Ground &g) {
			// somewhere solid is gone to beside, near enough to reach it
			const Cell &c = g.memory.at(nodeOf(at.at));
			const bool solid = at.high && c.known() && c.from == 0 && c.top >= STEPS;
			Goal goal{ .at = at.at, .within = within.value_or(solid ? BLOCK_NEAR : 0.7f) };
			goal.height = !at.high ? std::nullopt : std::optional<float>(solid ? BLOCK_HIGH : 1.6f);
			return std::vector<Goal>{ goal };
		});
	} else if (what) {
		const std::vector<u16> ids = names::blocks(*with.client.getNodeDefManager(), *what);
		if (ids.empty())
			throw Refusal{ "unknown_name", "no block in this world is called " + *what + ": find says what it knows of" };
		o.goals = with.knowledge.ask([from = now.state.foot, ids, within](const Knowledge::Ground &g) {
			// a few, so one it can't get to isn't the end: each well apart from the ones before
			std::vector<Goal> goals;
			for (const Memory::Found &f : g.memory.find(from, 256, 64, [&](u16 id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); })) {
				const v3f to = v3f::from(f.at);
				const bool apart = std::all_of(goals.begin(), goals.end(), [&](const Goal &other) { return (other.at - to).getLength() > 6; });
				if (apart && goals.size() < 4)
					goals.push_back({ .at = to, .within = within.value_or(BLOCK_NEAR), .height = BLOCK_HIGH });
			}
			return goals;
		});
		o.none = "it's seen no " + *what + " near here";
	} else {
		const Others::Other &other = entityOf(*entity, with);
		o.after = other.id;
		o.within = within.value_or(ENTITY_NEAR);
	}
	if (cuts.digs || cuts.builds)
		return cutting(with, cuts, std::move(o.goals), o.none);
	return std::make_unique<Going>(std::move(o));
}

std::unique_ptr<Skill> follow(Args &args, const With &with, const Now &)
{
	const std::optional<float> entity = args.number("entity", 0, 65535);
	const float within = args.number("within", 1, 32).value_or(3);
	const std::optional<float> seconds = args.number("seconds", 1, 3600);
	args.done();
	if (!entity)
		throw Refusal{ "bad_args", "follow needs entity: an id entities gave" };
	return std::make_unique<Going>(Going::Opts{ .with = with, .able = workshop::limits(9.81f), .after = entityOf(*entity, with).id, .within = within,
		.stays = true, .seconds = seconds });
}

std::unique_ptr<Skill> lookAt(Args &args, const With &with, const Now &)
{
	const std::optional<Args::At> at = args.at("at", false);
	const std::optional<float> entity = args.number("entity", 0, 65535);
	args.done();
	if (!!at + !!entity != 1)
		throw Refusal{ "bad_args", "lookAt needs at (a place) or entity (an id entities gave)" };
	if (at)
		return std::make_unique<Looking>(at->at);
	const Others::Other &o = entityOf(*entity, with);
	return std::make_unique<Looking>(o.at + v3f(0, o.tall * 0.8f, 0));
}

} // namespace headless::skills
