// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/going.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace headless::skills {

using namespace navigate;

namespace {

// Unseen for so long and it's lost, s; and its goal's moved when who it's after has, nodes.
constexpr float LOST = 10;
// Beside where they were last seen: s unseen before it stops and turns to look there, s it looks there, and s to look all
// round after. Only then are they lost: walking, it looks where it's going, and they may be right behind it.
constexpr float GLIMPSED = 0.5f, LOOKS = 1.5f, ROUND = 3;
constexpr float EYE = 1.6f; // over its feet, nodes
constexpr float UNKNOWN = 3; // or not known of at all, s
constexpr float MOVED = 0.75f;

const char *doing(const State &s) { return s.busy ? "climbing over" : s.swimming ? "swimming" : s.climbing ? "climbing" : s.ground ? "walking" : "in the air"; }

} // namespace

Stepped Going::step(const Now &now)
{
	m_took += now.dt;
	m_foot = now.state.foot;
	tell(now);
	if (now.player.isDead())
		return failed({ "died", "it died on the way", m_said });
	if (now.put)
		return failed({ "moved", "it was put somewhere else on the way", m_said });
	if (o.seconds && m_took >= *o.seconds)
		return arrived(now);

	if (o.goals.valid()) {
		if (!ready(o.goals))
			return { .keys = Keys{ .yaw = now.yaw, .pitch = now.pitch } };
		m_goals = o.goals.get();
		if (m_goals.empty())
			return failed({ "unknown_place", o.none });
		set(m_goals.front());
	}
	if (o.after)
		if (std::optional<Stepped> over = chase(now))
			return *over;
	if (now.crossed && m_journey) {
		// into another grid of the planet: where it was going, as that grid has it. What's behind it stays in the old
		// one, and is out of reach by its old place
		const planet::Atlas *atlas = o.with.client.getAtlas();
		Goal goal = m_journey->goal();
		const auto to = atlas ? atlas->carry(now.crossed->X, now.crossed->Y, now.crossed->Z, goal.at.X, goal.at.Y, goal.at.Z) : std::nullopt;
		if (!to)
			return failed({ "crossed", "it crossed into another of the planet's grids, and where it was going isn't in this one", m_said });
		goal.at = v3f(to->x, to->y, to->z);
		m_goals = { goal };
		m_goal = 0;
		set(goal);
	}

	if (ready(m_planning)) {
		const plan::Route route = m_planning.get();
		if (!m_stale)
			m_journey->planned(route);
		m_stale = false;
	}
	Journey::Told told = m_journey->step(now.state, now.dt);
	if (told.ask) {
		// (it asks for one at a time; a new journey may ask while the old one's is still being worked out: that's let go)
		m_stale = false;
		m_planning = o.with.knowledge.ask([ask = *told.ask](const Knowledge::Ground &g) { return plan::route(g.memory.window(nodeOf(ask.from)), ask); });
	}
	if (told.end) {
		Stepped end = ended(*told.end, now);
		// somewhere else it could go for the same thing
		if (end.end->failed && !o.after && m_goal + 1 < m_goals.size()) {
			set(m_goals[++m_goal]);
			return { .keys = Keys{ .yaw = now.yaw, .pitch = now.pitch } };
		}
		return end;
	}
	// there, and staying: it watches who it's with, so it sees them go
	if (const Others::Other *with = o.after ? o.with.others.find(*o.after) : nullptr; with && now.state.ground && m_journey->goal().met(m_foot)) {
		const Keys watching = toward(*with, now);
		told.keys.yaw = watching.yaw;
		told.keys.pitch = watching.pitch;
	}
	return { .keys = told.keys };
}

std::optional<Stepped> Going::chase(const Now &now)
{
	const Others::Other *other = o.with.others.find(*o.after);
	const bool near = other && std::hypot(other->at.X - now.state.foot.X, other->at.Z - now.state.foot.Z) <= o.within + 1;
	m_unknown = other ? 0 : m_unknown + now.dt; // (over a planet's seam, everyone's met again)
	if (!other && m_journey && m_unknown < UNKNOWN)
		return std::nullopt;
	// (its own time without them, not the time since they were seen: asked again, it looks again)
	m_unseen = other && o.with.others.ago(*other) < GLIMPSED ? 0 : m_unseen + now.dt;
	// gone from where it was last seen, or not seen for too long
	if (!other || m_unseen > (near ? LOOKS + ROUND : LOST)) {
		Refusal lost{ "target_lost", "it lost sight of who it was after", m_said };
		if (other)
			lost.more["last_seen"] = place::rounded(other->at);
		return failed(lost);
	}
	if (!m_journey) {
		m_goals = { { .at = other->at, .within = o.within, .height = std::max(1.6f, o.within) } };
		set(m_goals.front());
	} else if ((m_journey->goal().at - other->at).getLength() > MOVED) {
		m_journey->toward(other->at, across(other->at));
	}
	if (near && m_unseen > 0 && now.state.ground && !now.state.busy)
		return Stepped{ .keys = toward(*other, now) };
	return std::nullopt;
}

Keys Going::toward(const Others::Other &other, const Now &now) const
{
	const v3f way = other.at + v3f(0, other.tall * 0.8f, 0) - (now.state.foot + v3f(0, EYE, 0));
	const float turned = std::max(0.0f, m_unseen - LOOKS) / ROUND * 2 * std::numbers::pi_v<float>;
	return { .yaw = std::atan2(-way.X, way.Z) + turned, .pitch = -std::atan2(way.Y, std::max(std::hypot(way.X, way.Z), 0.3f)) };
}

bool Going::across(const v3f &at) const
{
	const planet::Atlas *atlas = o.with.client.getAtlas();
	return atlas && atlas->carry(m_foot.X, m_foot.Y, m_foot.Z, at.X, at.Y, at.Z);
}

void Going::set(const Goal &goal)
{
	Goal to = goal;
	to.crosses = across(goal.at);
	m_journey.emplace(Journey::Opts{ .goal = to, .able = o.able, .stays = o.stays });
	m_stale = m_planning.valid();
}

Stepped Going::ended(Journey::Why why, const Now &now)
{
	Json::Value more = m_said;
	const std::optional<v3f> nearest = m_journey->nearest();
	switch (why) {
	case Journey::Why::Arrived:
		return arrived(now);
	case Journey::Why::NoWay:
		if (nearest)
			more["nearest"] = place::rounded(*nearest);
		return failed({ "no_way", "there's no way there that it can find: the nearest it can get is `nearest`", more });
	case Journey::Why::Stuck:
		return failed({ "stuck", "there looked to be a way, and it couldn't make it go: something's in it that it can't see or climb", more });
	case Journey::Why::GaveUp:
		return failed({ "gave_up", "it was still looking for a way there after " + std::to_string((int)m_took) + " s", more });
	case Journey::Why::Dropped:
		return failed({ "no_footing", "it isn't standing anywhere it can walk from", more });
	}
	throw std::logic_error("a journey ended no way there is");
}

Stepped Going::arrived(const Now &now) const
{
	Json::Value v;
	v["outcome"] = o.stays ? "followed" : "arrived";
	v["at"] = place::rounded(now.state.foot);
	v["took"] = place::round(m_took);
	return finished(v);
}

void Going::tell(const Now &now)
{
	m_said["at"] = place::rounded(now.state.foot);
	m_said["took"] = place::round(m_took);
	m_said["doing"] = doing(now.state);
	if (m_journey)
		m_said["left"] = place::round(m_journey->left(now.state.foot));
}

} // namespace headless::skills
