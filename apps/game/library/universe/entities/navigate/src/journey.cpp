#include "library/universe/entities/navigate/src/journey.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace navigate {

namespace {

constexpr float AGAIN = 1.0f;     // s: a route's planned again, as it goes
constexpr float LOOKING = 0.2f;   // s: and as it looks at what it hadn't seen
constexpr float STILLED = 0.3f;   // nodes/s: slower than this on the ground, it's at rest
constexpr float SOONEST = 0.1f;   // s between any two asks
constexpr float LOOKED = 10000;   // places a plan looked at for each s more till the next: a dear one's asked for less
constexpr float ROUND = 3;        // s to look all round
constexpr size_t ROUNDS = 5;      // times it does, in all, and never twice within APART nodes
constexpr float APART = 4;
constexpr int STUCKS = 6;         // ways that wouldn't go about one place, before it's stuck
constexpr int ALL_STUCKS = 30;     // and in all, wherever they were
constexpr float ELSEWHERE = 5;    // nodes from where one was that the next is another matter
constexpr int FORGIVES = 2;       // times that, with no other way, those that wouldn't go are tried again
constexpr int SHORTS = 3;         // times it got no nearer
constexpr float STILL = 25;       // s within ROAM nodes of one place: going nowhere
constexpr float ROAM = 3;
constexpr float HELD = 5;         // s within HOLDS nodes of one place: whatever it's trying there isn't going
constexpr float HOLDS = 0.8f;
constexpr float LONGEST = 240;    // s it may take, and this many times what walking straight there would: round the
constexpr float TIMES = 10;       // foot of a hill for the one way up it is a long walk, more so found as it goes
constexpr float TRIES = 5;        // s between two nodes, in all: whatever's in the way there stays in it
constexpr size_t TRIED = 48;      // pairs timed
constexpr float LEG_WITHIN = 6;   // nodes: near enough to a place on the way
constexpr size_t SHUT = 32;       // pairs remembered

} // namespace

Journey::Told Journey::ended(Why why) const
{
	Told out;
	out.end = why;
	return out;
}

bool Journey::overdue(const Shut &between, float dt)
{
	const auto it = std::find_if(m_tried.begin(), m_tried.end(), [&](const Tried &t) { return t.between == between; });
	if (it == m_tried.end()) {
		if (m_tried.size() >= TRIED)
			m_tried.erase(m_tried.begin());
		m_tried.push_back({ between, dt });
		return false;
	}
	if ((it->took += dt) < TRIES)
		return false;
	m_tried.erase(it);
	return true;
}

std::optional<Goal> Journey::heading(const v3f &foot)
{
	const Goal &goal = m_opts.goal;
	if (m_direct)
		return goal;
	if (m_leg && !m_leg->met(foot) && std::hypot(foot.X - goal.at.X, foot.Z - goal.at.Z) > Far::NEAR)
		return m_leg;
	const std::optional<v3f> to = m_far.toward(foot, goal.at);
	if (!to)
		return std::nullopt;
	if (*to == goal.at) {
		m_leg.reset();
		return goal;
	}
	m_leg = Goal{ .at = *to, .within = LEG_WITHIN, .height = std::nullopt, .crosses = goal.crosses };
	return m_leg;
}

bool Journey::looks(const v3f &from, bool now)
{
	if (m_rounds.size() >= ROUNDS || std::any_of(m_rounds.begin(), m_rounds.end(), [&](const v3f &r) { return (r - from).getLength() < APART; }))
		return false;
	if (now)
		m_rounds.push_back(from);
	return true;
}

std::optional<Journey::Told> Journey::round(const State &now, Why why)
{
	m_nearest = now.foot;
	m_want = true;
	m_direct = false;
	m_walker.drop();
	// on the way to somewhere far, only this way's shut
	if (m_leg) {
		m_far.shut(now.foot, m_leg->at);
		m_leg.reset();
		m_stuck = m_short = 0;
		return std::nullopt;
	}
	return ended(why);
}

Journey::Told Journey::step(const State &now, float dt)
{
	Told out;
	out.keys.yaw = now.yaw;
	out.keys.jump = now.swimming; // whatever else it's doing, it doesn't sink
	const bool held = now.ground || now.swimming || now.climbing;
	if (m_opts.goal.met(now.foot) && held) {
		if (!m_opts.stays)
			return ended(Why::Arrived);
		m_walker.drop();
		m_anchor = now.foot;
		m_still = 0;
		m_want = true;
		return out; // stands, till it moves off
	}

	// whatever each route says, it ends
	if (m_most == 0)
		m_most = LONGEST + TIMES * (m_opts.goal.at - now.foot).getLength() / m_opts.able.walk;
	if ((m_went += dt) > m_most && !m_opts.stays)
		return ended(Why::GaveUp);

	// round and round one place is no way of getting anywhere, whatever each route says
	if ((now.foot - m_anchor).getLength() > ROAM) {
		m_anchor = now.foot;
		m_still = 0;
	} else if ((m_still += dt) > STILL) {
		m_still = 0;
		if (std::optional<Told> end = round(now, Why::Stuck))
			return *end;
	}

	// caught hold of something with no route to go by: a hang lasts till something's pressed, and no plan starts from one
	if (now.busy && !m_walker.has()) {
		out.keys = m_walker.step(now, dt).keys;
		return out;
	}

	if (m_round > 0) {
		m_round -= dt;
		m_want = m_round <= 0;
		out.keys.yaw = 2 * std::numbers::pi_v<float> * m_round / ROUND;
		out.keys.pitch = 0.35f; // (the ground, more than the sky)
		if (!m_want)
			return out;
	}

	if (m_waiting && held && !now.busy) {
		const plan::Route route = std::move(*m_waiting);
		m_waiting.reset();
		if (route.sliding && !route.arrives()) {
			m_walker.drop(); // it's no answer till it's stopped
			m_want = true;
		} else if (route.end == plan::Route::End::Nowhere) {
			// (under water there's nothing to stand on or swim along till it's up)
			if (!now.swimming && ++m_short > SHORTS)
				return ended(Why::Dropped);
			m_want = true;
		} else if (route.arrives()) {
			m_short = 0;
			m_direct = !m_leg;
			m_reaches = !m_leg && route.end == plan::Route::End::Reaches;
			take(route);
		} else {
			// as near as it can: gone to while that's nearer; then, that's all there is
			const v3f end = route.steps.back().at.foot();
			const bool nearer = (end - now.foot).getLength() > 1.5f;
			m_nearest = end;
			if (route.end == plan::Route::End::Short && !m_shut.empty() && m_forgiven < FORGIVES) {
				m_forgiven++;
				m_shut.clear();
				m_want = true;
			} else if (route.end == plan::Route::End::Short && looks(now.foot)) {
				// all it knows of doesn't get there: there may be a way it hasn't turned to see
				m_round = ROUND;
				m_walker.drop();
				return out;
			} else if (route.end == plan::Route::End::Short && nearer && looks(end, false)) {
				m_reaches = false; // nor from here: from as near as it can get, it may
				take(route);
			} else if (route.end == plan::Route::End::Short || !nearer) {
				if (route.end == plan::Route::End::Short || ++m_short > SHORTS) {
					std::optional<Told> over = round(now, Why::NoWay);
					m_nearest = end;
					if (over)
						return *over;
				}
			} else {
				m_reaches = false;
				take(route);
			}
		}
	}

	m_age += dt;
	if ((now.foot - m_hold).getLength() > HOLDS || now.busy) {
		m_hold = now.foot;
		m_held = 0;
	}
	if (m_walker.has()) {
		Walker::Stepped went = m_walker.step(now, dt);
		const bool overlong = m_walker.has() && !now.busy && !went.unsure && overdue(m_walker.between(now), dt);
		if ((m_held += dt) > HELD || overlong) {
			m_held = 0;
			went.is = Walker::Is::Stuck;
		}
		out.keys = went.keys;
		switch (went.is) {
		case Walker::Is::Going:
			break;
		case Walker::Is::Stuck:
			m_shut.push_back(m_walker.between(now));
			m_nodes.clear();
			if (m_shut.size() > SHUT)
				m_shut.erase(m_shut.begin());
			m_walker.drop();
			m_want = true;
			if ((now.foot - m_caught).getLength() > ELSEWHERE)
				m_stuck = 0; // it got on since the last: that wasn't this
			m_caught = now.foot;
			if (++m_stuck > STUCKS || ++m_stucks > ALL_STUCKS)
				if (std::optional<Told> end = round(now, Why::Stuck))
					return *end;
			break;
		case Walker::Is::Done:
			if (m_reaches && !m_opts.stays)
				return ended(Why::Arrived);
			[[fallthrough]];
		case Walker::Is::Lost:
			m_walker.drop();
			m_want = true;
			break;
		}
		m_want |= went.opened || m_age > (went.unsure ? LOOKING + m_dear / 4 : AGAIN + m_dear);
	}
	if (m_want && !m_asked && (m_age > SOONEST || m_planned == 0)) {
		const std::optional<Goal> to = heading(now.foot);
		if (!to)
			return ended(Why::NoWay);
		out.ask = plan::Ask{ .from = now.foot, .goal = *to, .able = m_opts.able, .shut = m_shut, .stands = now.ground,
			.rests = now.ground && now.velocity.getLength() < STILLED, .kept = m_nodes };
		m_asked = true;
		m_want = false;
		m_age = 0;
	}
	return out;
}

void Journey::take(const plan::Route &route)
{
	m_nodes = route.nodes;
	m_walker.take(route);
}

void Journey::planned(const plan::Route &route)
{
	m_asked = false;
	m_planned++;
	m_dear = route.looked / LOOKED;
	m_waiting = route;
}

void Journey::toward(const v3f &at, bool crosses)
{
	if ((at - m_opts.goal.at).getLength() < 0.5f && crosses == m_opts.goal.crosses)
		return;
	m_reaches = false;
	m_opts.goal.at = at;
	m_opts.goal.crosses = crosses;
	m_leg.reset();
	m_direct = false;
	m_far = Far();
	m_shut.clear();
	m_stuck = m_short = 0;
	m_want = true;
}

float Journey::left(const v3f &foot) const
{
	const float straight = (m_opts.goal.at - foot).getLength();
	return m_leg || !m_walker.has() ? straight : std::max(straight, m_walker.left(foot));
}

} // namespace navigate
