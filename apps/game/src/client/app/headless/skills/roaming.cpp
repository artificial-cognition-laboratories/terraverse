// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/roaming.h"
#include "src/client/app/headless/memories.h"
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

constexpr float LEG = 24;     // nodes gone at a time
constexpr float LOOKS = 1.5f; // s between looks through what it knows for what it's after
constexpr float SEES = 48;    // nodes: how near what it's after must be to be found
constexpr int BAULKED = 4;    // legs that came to nothing, one after another, before that's all it can do

const std::vector<std::pair<const char *, v3f>> &ways()
{
	static const std::vector<std::pair<const char *, v3f>> table = { { "north", v3f(0, 0, 1) }, { "north-east", v3f(0.707f, 0, 0.707f) }, { "east", v3f(1, 0, 0) },
		{ "south-east", v3f(0.707f, 0, -0.707f) }, { "south", v3f(0, 0, -1) }, { "south-west", v3f(-0.707f, 0, -0.707f) }, { "west", v3f(-1, 0, 0) }, { "north-west", v3f(-0.707f, 0, 0.707f) } };
	return table;
}

/*
	Off to where it hasn't been: a way it's told, or whichever's furthest from everywhere it has. It ends when it's gone as
	far as it was to, or as soon as it comes across what it's after.
*/
class Exploring : public Skill
{
public:
	Exploring(const With &with, std::optional<v3f> way, float far, std::string after, std::vector<u16> ids, const Now &now) :
		m_with(with), m_way(way), m_far(far), m_after(std::move(after)), m_ids(std::move(ids)), m_from(now.state.foot) {}

	Stepped step(const Now &now) override
	{
		m_foot = now.state.foot;
		m_took += now.dt;
		if (now.crossed || now.put)
			m_from = m_foot;
		if (!m_after.empty())
			if (std::optional<Stepped> found = look(now))
				return *found;
		if ((m_foot - m_from).getLength() >= m_far - 3)
			return done(m_after.empty() ? "explored" : "not_found");
		if (!m_going) {
			const v3f way = m_way.value_or(fresh());
			const float leg = std::min(LEG, std::max(m_far - (m_foot - m_from).getLength(), 6.f));
			std::promise<std::vector<Goal>> goals;
			std::vector<Goal> to;
			const float ahead = std::atan2(way.Z, way.X);
			for (const float turn : { 0.f, 0.5f, -0.5f, 1.f, -1.f })
				to.push_back({ .at = m_foot + v3f(std::cos(ahead + turn), 0, std::sin(ahead + turn)) * leg, .within = 4, .height = std::nullopt });
			goals.set_value(to);
			m_going = std::make_unique<Going>(Going::Opts{ .with = m_with, .able = workshop::limits(9.81f), .goals = goals.get_future() });
		}
		Stepped went = m_going->step(now);
		if (!went.end)
			return went;
		m_going.reset();
		m_with.memories.been(m_foot);
		if (went.end->failed) {
			if (went.end->failed->code == "died" || went.end->failed->code == "moved" || ++m_baulked >= BAULKED) {
				for (const std::string &key : sofar().getMemberNames())
					went.end->failed->more[key] = sofar()[key];
				return went;
			}
		} else {
			m_baulked = 0;
		}
		return { .keys = Keys{ .yaw = now.yaw, .pitch = now.pitch } };
	}
	Json::Value progress() const override { return sofar(); }
	Json::Value sofar() const override
	{
		Json::Value v;
		v["at"] = place::rounded(m_foot);
		v["went"] = place::round((m_foot - m_from).getLength());
		v["way"] = wayTo(m_from, m_foot);
		v["took"] = place::round(m_took);
		return v;
	}

private:
	std::optional<Stepped> look(const Now &now)
	{
		for (const Others::Other &o : m_with.others.near(m_foot, SEES))
			if (names::matches(o.name, m_after) && m_with.others.ago(o) < 3) {
				Json::Value v = sofar();
				v["outcome"] = "found";
				v["found"]["entity"] = o.id;
				v["found"]["name"] = o.name;
				v["found"]["at"] = place::rounded(o.at);
				return finished(v);
			}
		if (m_ids.empty())
			return std::nullopt;
		if (m_looking.valid()) {
			if (m_looking.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
				return std::nullopt;
			for (const Memory::Found &f : m_looking.get()) {
				Json::Value v = sofar();
				v["outcome"] = "found";
				v["found"]["block"] = m_with.client.ndef()->get((content_t)f.what).name;
				v["found"]["at"] = place::rounded(v3f::from(f.at));
				v["found"]["away"] = place::round(f.away);
				return finished(v);
			}
		}
		if ((m_looks -= now.dt) <= 0) {
			m_looks = LOOKS;
			m_looking = m_with.knowledge.ask([from = m_foot, ids = m_ids](const Knowledge::Ground &g) {
				return g.memory.find(from, SEES, 1, [&](u16 id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); });
			});
		}
		return std::nullopt;
	}
	// The way that ends furthest from everywhere it's been.
	v3f fresh() const
	{
		v3f best = ways().front().second;
		float most = -1;
		for (const auto &[name, way] : ways()) {
			float nearest = 1e9f;
			for (const v3f &was : m_with.memories.trail)
				nearest = std::min(nearest, (m_foot + way * LEG - was).getLength());
			if (nearest > most)
				most = nearest, best = way;
		}
		return best;
	}
	Stepped done(const char *outcome) const
	{
		Json::Value v = sofar();
		v["outcome"] = outcome;
		return finished(v);
	}

	With m_with;
	std::optional<v3f> m_way;
	float m_far;
	std::string m_after;
	std::vector<u16> m_ids;
	v3f m_from, m_foot;
	std::unique_ptr<Going> m_going;
	std::future<std::vector<Memory::Found>> m_looking;
	float m_looks = 0, m_took = 0; // s
	int m_baulked = 0;
};

} // namespace

std::unique_ptr<Skill> explore(Args &args, const With &with, const Now &now)
{
	const std::optional<std::string> way = args.text("way"), after = args.text("for");
	const float far = args.number("far", 8, 512).value_or(64);
	args.done();
	std::optional<v3f> to;
	if (way) {
		const auto is = std::find_if(ways().begin(), ways().end(), [&](const auto &w) { return *way == w.first; });
		if (is == ways().end())
			throw Refusal{ "bad_args", "way is north, north-east, east, south-east, south, south-west, west or north-west" };
		to = is->second;
	}
	return std::make_unique<Exploring>(with, to, far, after.value_or(""), after ? names::blocks(*with.client.ndef(), *after) : std::vector<u16>{}, now);
}

std::unique_ptr<Skill> remember(Args &args, const With &with, const Now &now)
{
	const std::optional<std::string> name = args.text("name");
	const std::optional<Args::At> at = args.at("at", false);
	args.done();
	if (!name || name->empty() || name->size() > 60)
		throw Refusal{ "bad_args", "remember needs name: what to call the place" };
	const v3f there = at ? at->at : now.state.foot;
	with.memories.remember(*name, there);
	Json::Value v;
	v["name"] = *name;
	v["at"] = place::rounded(there);
	return answered(v);
}

std::unique_ptr<Skill> places(Args &args, const With &with, const Now &now)
{
	args.done();
	Json::Value v;
	v["places"] = v["stores"] = Json::Value(Json::arrayValue);
	const auto said = [&](const v3f &at, double when) {
		Json::Value one;
		one["at"] = place::rounded(at);
		one["away"] = place::round((at - now.state.foot).getLength());
		one["way"] = wayTo(now.state.foot, at);
		one["ago"] = place::round(with.memories.now() - when);
		return one;
	};
	for (const auto &[name, p] : with.memories.places) {
		Json::Value one = said(p.at, p.when);
		one["name"] = name;
		v["places"].append(one);
	}
	for (const auto &[at, s] : with.memories.stores) {
		Json::Value one = said(v3f::from(at), s.when);
		one["block"] = s.what;
		one["holds"] = Json::Value(Json::objectValue);
		for (const auto &[item, count] : s.holds)
			one["holds"][item] = count;
		v["stores"].append(one);
	}
	return answered(v);
}

std::unique_ptr<Skill> forget(Args &args, const With &with, const Now &)
{
	const std::optional<std::string> name = args.text("name");
	args.done();
	if (!name)
		throw Refusal{ "bad_args", "forget needs name: a place it remembers" };
	if (!with.memories.places.erase(*name))
		throw Refusal{ "unknown_place", "it remembers nowhere called " + *name };
	Json::Value v;
	v["forgot"] = *name;
	return answered(v);
}

} // namespace headless::skills
