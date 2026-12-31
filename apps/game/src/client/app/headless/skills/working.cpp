// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/working.h"
#include "src/client/app/headless/hands/things.h"
#include "src/client/app/headless/skills/breaking.h"
#include "src/client/app/headless/skills/cookbook.h"
#include "src/client/app/headless/skills/names.h"
#include "src/client/app/headless/skills/others.h"
#include "src/client/app/headless/skills/picking.h"
#include "src/client/app/headless/skills/reach.h"
#include "src/client/world/dig/timed.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/itemgroup.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/runtime/state/map/map.h"
#include <algorithm>
#include <cmath>

namespace headless::skills {

using namespace navigate;

namespace {

constexpr int GIVES_UP = 5;      // blocks it couldn't get to before it stops trying others

class Digging : public Skill
{
public:
	Digging(const With &with, std::unique_ptr<Which> which, int count, bool collects) :
		m_with(with), m_which(std::move(which)), m_count(count), m_collects(collects), m_before(Cookbook::has(with.things)) {}

	Stepped step(const Now &now) override
	{
		m_foot = now.state.foot;
		if (m_picking) {
			if (std::optional<Stepped> going = m_picking->step(now))
				return *going;
			m_picking.reset();
			if (m_dug >= m_count || m_last)
				return done();
		}
		if (!m_breaking) {
			const auto found = m_which->ask(now.state.foot, m_tried);
			if (!found)
				return idle(now);
			if (!*found) {
				if (m_dug > 0)
					return collect(now, true);
				return failed(m_why.value_or(Refusal{ "unknown_place", "it knows of none near here: explore, and look again" }));
			}
			m_at = **found;
			if (nodeAt(m_with, m_at).getContent() == CONTENT_AIR)
				return failed({ "nothing_there", "there's nothing at that place to dig" });
			m_block = featuresAt(m_with, m_at).name;
			m_breaking.emplace(m_with, m_at);
		}
		std::optional<Stepped> going = m_breaking->step(now);
		if (going && !going->end)
			return *going;
		m_tried.insert(m_at);
		m_breaking.reset();
		if (going) {
			const Refusal &why = *going->end->failed;
			// (dying, or being put elsewhere, isn't this block's fault: no other's tried)
			if (why.code == "died" || why.code == "moved" || ++m_missed >= GIVES_UP)
				return m_dug > 0 ? done() : failed(why);
			m_why = why;
			return idle(now);
		}
		m_dug++;
		m_names[m_block]++;
		if (m_dug >= m_count)
			return collect(now, true);
		// now and then, so what's dropped isn't left far behind
		return m_dug % 4 == 0 ? collect(now, false) : idle(now);
	}
	Json::Value progress() const override { return sofar(); }
	Json::Value sofar() const override
	{
		Json::Value v;
		v["dug"] = m_dug;
		for (const auto &[name, count] : m_names)
			v["blocks"][name] = count;
		v["gained"] = gained(m_before, Cookbook::has(m_with.things));
		v["at"] = place::rounded(m_foot);
		return v;
	}

private:
	Stepped collect(const Now &now, bool last)
	{
		m_last = last;
		if (!m_collects)
			return last ? done() : idle(now);
		// (a tree comes down all round its foot)
		m_picking = std::make_unique<PickingUp>(PickingUp::Opts{ .with = m_with, .round = v3f::from(m_at), .within = 7 });
		return idle(now);
	}
	Stepped done()
	{
		Json::Value v = sofar();
		v["outcome"] = m_dug >= m_count ? "dug" : "dug_some";
		if (m_dug < m_count && m_why)
			v["why"] = m_why->why;
		return finished(v);
	}

	With m_with;
	std::unique_ptr<Which> m_which;
	int m_count;
	bool m_collects;
	std::map<std::string, int> m_before, m_names;
	std::set<v3s16> m_tried;
	std::optional<Breaking> m_breaking;
	std::unique_ptr<PickingUp> m_picking;
	std::optional<Refusal> m_why; // why the last it couldn't was
	v3s16 m_at;
	v3f m_foot;
	std::string m_block;
	int m_dug = 0, m_missed = 0;
	bool m_last = false;
};

class Using : public Skill
{
public:
	Using(const With &with, std::unique_ptr<Which> which, std::optional<Reach> reach) : m_with(with), m_which(std::move(which)), m_reach(std::move(reach)) {}

	Stepped step(const Now &now) override
	{
		if (!m_reach) {
			const auto found = m_which->ask(now.state.foot, {});
			if (!found)
				return { .keys = Keys{ .yaw = now.yaw, .pitch = now.pitch } };
			if (!*found)
				return failed({ "unknown_place", "it knows of none near here" });
			m_at = *found;
			if (!featuresAt(m_with, *m_at).rightclickable && itemgroup_get(featuresAt(m_with, *m_at).groups, "seat") == 0 && itemgroup_get(featuresAt(m_with, *m_at).groups, "bed") == 0)
				return failed({ "not_used", featuresAt(m_with, *m_at).name + " isn't something that's used" });
			m_reach.emplace(blockAt(m_with, *m_at));
		}
		if (m_since == 0) {
			if (std::optional<Stepped> going = m_reach->step(now))
				return *going;
			m_since += now.dt;
			return { .keys = m_reach->steady(now), .hands = Hands::Pressed{ .use = true } };
		}
		m_since += now.dt;
		if (m_since < 0.5f)
			return { .keys = m_reach->steady(now), .hands = Hands::Pressed{} };
		Json::Value v;
		v["outcome"] = "used";
		if (m_at)
			v["block"] = featuresAt(m_with, *m_at).name;
		if (const std::optional<Things::Station> open = m_with.things.station())
			v["open"] = open->kind;
		return finished(v);
	}

private:
	With m_with;
	std::unique_ptr<Which> m_which;
	std::optional<v3s16> m_at;
	std::optional<Reach> m_reach;
	float m_since = 0; // s since it was used
};

} // namespace

std::unique_ptr<Skill> dig(Args &args, const With &with, const Now &)
{
	const std::optional<Args::At> at = args.at("at", false);
	const std::optional<std::string> what = args.text("what");
	const int count = (int)args.number("count", 1, 64).value_or(1);
	const bool collects = args.flag("pick_up").value_or(true);
	args.done();
	if (at && count > 1)
		throw Refusal{ "bad_args", "count goes with what: at is one block" };
	return std::make_unique<Digging>(with, whichBlock(at, what, with), count, collects);
}

std::unique_ptr<Skill> use(Args &args, const With &with, const Now &)
{
	const std::optional<Args::At> at = args.at("at", false);
	const std::optional<std::string> what = args.text("what");
	const std::optional<float> entity = args.number("entity", 0, 65535);
	args.done();
	if (entity) {
		if (at || what)
			throw Refusal{ "bad_args", "use takes one of: at, what or entity" };
		const Others::Other *o = with.others.find((u16)*entity);
		if (!o)
			throw Refusal{ "unknown_entity", "it knows of no entity " + std::to_string((int)*entity) + ": entities says which it does" };
		return std::make_unique<Using>(with, nullptr, std::optional<Reach>(std::in_place, entityOf(with, o->id, o->at)));
	}
	return std::make_unique<Using>(with, whichBlock(at, what, with), std::nullopt);
}

} // namespace headless::skills
