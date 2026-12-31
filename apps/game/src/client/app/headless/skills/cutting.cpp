// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/cutting.h"
#include "src/client/app/headless/hands/things.h"
#include "src/client/app/headless/skills/breaking.h"
#include "src/client/app/headless/skills/filling.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/itemgroup.h"
#include "src/engine/runtime/sim/machines/workshop/limits.h"
#include <cmath>

namespace headless::skills {

using namespace navigate;
using Fill = works::Work::Fill;

namespace {

constexpr float SEES = 0.35f;  // s after something's done before the way's found again: for its eyes to have it
constexpr float LOOKS = 1;     // s it looks about for
constexpr int GIVES_UP = 5;    // things it couldn't do, one after another
constexpr int NO_NEARER = 40;  // things done that got it no nearer, before there's no way
constexpr float STAND = 0.3f;  // nodes from where a thing's done from

// The land's own: what the generator lays. Never a trunk, which brings its tree down.
bool natural(const ContentFeatures &f)
{
	return f.name.starts_with("core:") && itemgroup_get(f.groups, "trunk") == 0;
}

class Cutting : public Skill
{
public:
	Cutting(const With &with, Cuts cuts, std::future<std::vector<Goal>> goals, std::string none) :
		m_with(with), m_cuts(cuts), m_asked(std::move(goals)), m_none(std::move(none)) {}

	Stepped step(const Now &now) override
	{
		m_took += now.dt;
		m_foot = now.state.foot;
		if (now.player.isDead())
			return failed({ "died", "it died on the way", sofar() });
		if (now.put || now.crossed)
			return failed({ now.put ? "moved" : "crossed", "it isn't where the way it was making was", sofar() });
		if (m_asked.valid()) {
			if (!ready(m_asked))
				return idle(now);
			const std::vector<Goal> goals = m_asked.get();
			if (goals.empty())
				return failed({ "unknown_place", m_none });
			m_goal = goals.front();
		}
		if (m_goal.met(now.state.foot) && now.state.ground)
			return arrived();
		if ((m_rests -= now.dt) > 0)
			return idle(now);
		if (m_going)
			return walk(now);
		if ((m_looks -= now.dt) > 0) // down before it, then out
			return { .keys = lookingAt(now, m_looks > LOOKS / 2 ? m_foot + ahead() * 2 - v3f(0, 1, 0) : m_foot + ahead() * 8), .hands = Hands::Pressed{} };
		if (m_first)
			return work(now);
		return plan(now);
	}
	Json::Value progress() const override { return sofar(); }
	Json::Value sofar() const override
	{
		Json::Value v;
		v["at"] = place::rounded(m_foot);
		v["took"] = place::round(m_took);
		v["dug"] = m_dug;
		v["built"] = m_built;
		v["doing"] = m_going ? "walking" : !m_first ? "finding a way" : m_filling ? "building" : "digging";
		return v;
	}

private:

	v3f ahead() const
	{
		v3f to = m_goal.at - m_foot;
		to.Y = 0;
		return to.normalize();
	}
	Stepped plan(const Now &now)
	{
		if (!m_finding.valid()) {
			if (!now.state.ground && !now.state.swimming && !now.state.climbing)
				return idle(now);
			m_finding = m_with.knowledge.ask([ask = plan::Ask{ .from = now.state.foot, .goal = m_goal, .able = workshop::limits(9.81f) }, may = may()](const Knowledge::Ground &g) {
				return works::way(g.memory.window(nodeOf(ask.from)), ask, may);
			});
			return idle(now);
		}
		if (!ready(m_finding))
			return idle(now);
		const works::Way way = m_finding.get();
		if (way.left < m_left - 0.5f) {
			m_left = way.left;
			m_idle = 0;
		} else if (!way.arrives && ++m_idle > NO_NEARER) {
			return noWay(way.left);
		}
		if (!way.first) {
			if (!way.arrives && m_looked && (*m_looked - way.end).getLength() < 1)
				return noWay(way.left);
			if (!way.arrives) { // as near as it can get by what it's seen: what's on from there is looked at
				m_looked = way.end;
				m_looks = LOOKS;
			}
			walkTo(way.arrives ? m_goal : Goal{ .at = way.end, .within = STAND, .height = 0.6f });
			return idle(now);
		}
		m_first = way.first;
		m_next = 0;
		if (std::hypot(m_first->stand.X - m_foot.X, m_first->stand.Z - m_foot.Z) > STAND || std::abs(m_first->stand.Y - m_foot.Y) > 0.6f)
			walkTo({ .at = m_first->stand, .within = STAND * 0.7f, .height = 0.6f });
		return idle(now);
	}
	Stepped noWay(float left) const
	{
		Json::Value more = sofar();
		more["left"] = place::round(left);
		const std::string what = m_cuts.digs && m_cuts.builds ? "digging and building" : m_cuts.digs ? "digging" : "building";
		return failed({ "no_way", "there's no way there that it can find or make, by " + what + " with what it has", more });
	}

	void walkTo(const Goal &goal)
	{
		std::promise<std::vector<Goal>> goals;
		goals.set_value({ goal });
		m_going = std::make_unique<Going>(Going::Opts{ .with = m_with, .able = workshop::limits(9.81f), .goals = goals.get_future() });
	}
	Stepped walk(const Now &now)
	{
		Stepped went = m_going->step(now);
		if (!went.end)
			return went;
		m_going.reset();
		return went.end->failed ? missed(*went.end->failed, now) : idle(now);
	}

	// The next block of it dug, or the one it wants put.
	Stepped work(const Now &now)
	{
		if (!m_breaking && !m_filling) {
			while (m_next < m_first->clear.size() && !featuresAt(m_with, m_first->clear[m_next]).walkable)
				m_next++;
			if (m_next < m_first->clear.size()) {
				const v3s16 at = m_first->clear[m_next];
				if (!natural(featuresAt(m_with, at)))
					return missed({ "not_its_own", "there's " + featuresAt(m_with, at).name + " in the way, which isn't the land's: dig it if you mean to" }, now);
				m_breaking.emplace(m_with, at);
			} else if (m_first->fill != Fill::None && !featuresAt(m_with, m_first->filled).walkable) {
				const std::optional<std::string> item = filler();
				if (!item)
					return missed({ "has_none", "it has nothing to build with" }, now);
				m_filling = std::make_unique<Filling>(m_with, *item, *m_first);
			} else {
				return over(now);
			}
		}
		std::optional<Stepped> going = m_breaking ? m_breaking->step(now) : m_filling->step(now);
		if (going && !going->end)
			return *going;
		const bool broke = m_breaking.has_value();
		m_breaking.reset();
		m_filling.reset();
		if (going)
			return missed(*going->end->failed, now);
		(broke ? m_dug : m_built)++;
		m_missed = 0;
		return broke ? idle(now) : over(now);
	}
	Stepped over(const Now &now)
	{
		m_first.reset();
		m_rests = SEES;
		return idle(now);
	}
	Stepped missed(const Refusal &why, const Now &now)
	{
		if (why.code == "died" || why.code == "moved" || why.code == "crossed" || ++m_missed >= GIVES_UP) {
			Refusal out = why;
			for (const Json::Value said = sofar(); const std::string &name : said.getMemberNames())
				out.more[name] = said[name];
			return failed(out);
		}
		return over(now);
	}
	Stepped arrived() const
	{
		Json::Value v = sofar();
		v.removeMember("doing");
		v["outcome"] = "arrived";
		return finished(v);
	}

	// What it may do now: what it can dig with what it has, and how many it has to build with.
	works::May may()
	{
		if (m_cuts.digs && m_digs.empty()) {
			const NodeDefManager &ndef = *m_with.client.ndef();
			m_digs.resize(ndef.size(), 0.f);
			for (u32 id = 0; id < ndef.size(); id++)
				if (const ContentFeatures &f = ndef.get((content_t)id); id != CONTENT_IGNORE && f.walkable && f.diggable && natural(f))
					if (const std::optional<Best> best = bestFor(m_with, MapNode((content_t)id)))
						m_digs[id] = std::max(best->takes, 0.05f);
		}
		works::May may{ .digs = m_digs, .builds = 0 };
		if (!m_cuts.digs)
			may.unseen = 0;
		each([&](const ItemStack &s) { may.builds += s.count; });
		return may;
	}
	// Each stack of what it can build with: whole blocks of the land's, that stay where they're put.
	template <class F> void each(F f) const
	{
		const InventoryList *main = m_cuts.builds ? m_with.things.list(Things::List::MAIN) : nullptr;
		for (u32 i = 0; main && i < main->getSize(); i++) {
			const ItemStack &s = main->getItem(i);
			content_t id;
			if (s.empty() || !m_with.client.ndef()->getId(s.name, id))
				continue;
			const ContentFeatures &d = m_with.client.ndef()->get(id);
			if (natural(d) && d.walkable && d.drawtype == NDT_NORMAL && itemgroup_get(d.groups, "falling_node") == 0)
				f(s);
		}
	}
	std::optional<std::string> filler() const
	{
		std::optional<std::string> out;
		each([&](const ItemStack &s) {
			if (!out)
				out = s.name;
		});
		return out;
	}

	With m_with;
	Cuts m_cuts;
	std::future<std::vector<Goal>> m_asked;
	std::string m_none;
	Goal m_goal;
	std::vector<float> m_digs; // s, by block: with the tools it had when it set out
	std::future<works::Way> m_finding;
	std::unique_ptr<Going> m_going;
	std::optional<works::Work> m_first; // what it's doing, or walking to do
	size_t m_next = 0;                  // of what that clears
	std::optional<Breaking> m_breaking;
	std::unique_ptr<Filling> m_filling;
	v3f m_foot;
	std::optional<v3f> m_looked;   // where it last went to look on from, there being no way it knew
	float m_took = 0, m_rests = 0; // s
	float m_looks = LOOKS;         // s it still has to look the way it's going: first of all, too
	float m_left = 1e9f;           // nodes: the nearest any way it's found has come
	int m_dug = 0, m_built = 0, m_missed = 0, m_idle = 0;
};

} // namespace

std::unique_ptr<Skill> cutting(const With &with, Cuts cuts, std::future<std::vector<Goal>> goals, const std::string &none)
{
	return std::make_unique<Cutting>(with, cuts, std::move(goals), none);
}

} // namespace headless::skills
