#include "library/universe/entities/navigate/src/walker.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace navigate {

namespace {

constexpr float REACHED = 0.35f, PASSING = 0.5f, LEVEL = 0.6f; // nodes: at a step, going on through one, and up or down of it
constexpr float ASTRAY = 1.6f, FALLEN = 1.4f;                  // off its way across, and under it
constexpr float NEARER = 0.1f;                                 // what counts as getting on
constexpr float WALL = 0.8f;        // nodes from the middle of a step up that it meets its side: half a node and its own radius
constexpr float RUN_UP = 0.4f;      // nodes off that side it steps back to
constexpr float BEHIND = 0.3f, ON_SPOT = 0.12f, CREEPS = 1; // beside a fall: how far behind its node's middle it runs up from, how near that is there, nodes/s
constexpr float SHORT = 0.6f, OVER = 0.45f, NEAR = 0.3f; // off the middle it may land: onto a step short of and past it, over a gap
constexpr float ASIDE = 0.35f;      // nodes to a side it may be, throwing itself
constexpr float EDGE = 0.7f;        // nodes from a node's middle its feet leave its edge
constexpr float UNSEEN = 1.75f;     // nodes from ground it hasn't seen it stops, and looks
constexpr float LOOKS = 2.5f;       // s it looks before that's no way to go
constexpr float FROM_THERE = 0.4f;  // s it looks from where it stopped, before going up to the edge to look over
constexpr float BRINK = 0.42f;      // nodes from a node's middle it goes, to look over its edge: its feet still on it
constexpr float EYE = 1.6f, GLANCE = 0.25f; // nodes; radians down it looks as it goes
constexpr float SECOND = 0.12f;     // s off the ground its hands go for the edge
constexpr float HANDS_FROM = 0.3f, HANDS_TO = 2.0f; // nodes over its feet an edge is to hand (movement's MOST_REACH)
constexpr float HANGS = 0.4f, PULLS = 1.2f; // s still by its hands before it pulls up, and between tries (the second lets go)
constexpr float DOOR_REACH = 1.9f, DOOR_AGAIN = 0.8f;
constexpr float MOVES_ON = 0.3f;    // nodes: less than this, it's where it was
constexpr float HOPS = 0.4f;        // s held by a slope's steeper face (a walk up it's its average) before it jumps at it
constexpr float HELD = 0.25f;       // s where it was: whatever it pushes at has stopped it
constexpr float WEDGED = 1.2f;      // s where it was on the ground, meaning to move: held on every side, with no room to run up
constexpr float HOP = 0.5f;         // s from one hop out of there to the next
constexpr float STANDS = 3;         // s where it was, whatever it's trying: that isn't going
constexpr float CAREFUL = 1.6f;     // nodes/s beside a fall: ground that dips there isn't flown off
constexpr float WANDERS = 0.25f, SWERVES = 0.25f, DIPS = 0.25f; // nodes off its way, radians, and nodes down a node: beside a fall, that's slowed for
constexpr float RUNS_FROM = 4, RUNS_TO = 1; // nodes clear ahead it takes to a run for, and that it's walking again by
constexpr float RUNWAY = 1.5f;      // nodes back from a node's middle it takes a run at a gap from
constexpr float ALIGNED = 0.7f;     // radians: turned further than this from its way, it turns before it goes

// How long each way of going may be no nearer before it's stuck, s.
constexpr float PATIENCE[] = { 2.4f, 2.6f, 2.0f, 3.0f, 3.0f, 3.0f, 2.5f, 3.5f };

float flat(const v3f &a, const v3f &b) { return std::hypot(a.X - b.X, a.Z - b.Z); }
float turned(float a, float b) { return std::fabs(std::remainder(a - b, 2 * std::numbers::pi_v<float>)); }

// A jump: s from the ground till it's `rise` up, on its way up and on its way down. None: it doesn't get there.
struct Flight { float up, down; };
std::optional<Flight> flight(const Able &able, float rise)
{
	const float left = 2 * able.gravity * (able.leaps - rise);
	if (left < 0)
		return std::nullopt;
	const float from = std::sqrt(2 * able.gravity * able.leaps);
	return Flight{ (from - std::sqrt(left)) / able.gravity, (from + std::sqrt(left)) / able.gravity };
}

} // namespace

void Walker::take(const plan::Route &route)
{
	const std::optional<plan::Step> was = m_steps.empty() ? std::nullopt : std::optional<plan::Step>(m_steps[m_to]);
	m_steps = route.steps;
	// (the first is where it is: gone back to only when it's all there is)
	m_to = m_steps.size() > 1 ? 1 : 0;
	m_set_off.reset();
	// the same step as it was on: how that's going goes on (a route's found again each second)
	if (was && was->at.node == m_steps[m_to].at.node && was->how == m_steps[m_to].how && was->guessed == m_steps[m_to].guessed)
		return;
	m_nearest = 1e9f;
	m_since = 0;
	m_back = false;
}

bool Walker::there(const State &now) const
{
	const plan::Step &s = m_steps[m_to];
	const v3f at = s.at.foot();
	const bool last = m_to + 1 == m_steps.size();
	const float level = s.how == How::Swim ? 1.2f : LEVEL;
	if (std::fabs(now.foot.Y - at.Y) > level)
		return false;
	if (!now.ground && !now.swimming && !now.climbing && s.how != How::Walk)
		return false; // (over it isn't on it)
	const bool plain = s.how == How::Walk && !last && m_steps[m_to + 1].how == How::Walk;
	if (flat(now.foot, at) < (plain ? PASSING : REACHED))
		return true;
	// gone by it, near enough
	if (m_to == 0)
		return false;
	const v3f from = m_steps[m_to - 1].at.foot();
	const v3f way(at.X - from.X, 0, at.Z - from.Z), past(now.foot.X - at.X, 0, now.foot.Z - at.Z);
	return way.dotProduct(past) > 0 && past.getLength() < 0.9f;
}

bool Walker::turns() const
{
	if (m_to == 0 || m_to + 1 >= m_steps.size())
		return m_to + 1 == m_steps.size();
	const v3f was = m_steps[m_to - 1].at.foot(), at = m_steps[m_to].at.foot(), next = m_steps[m_to + 1].at.foot();
	// (beside a fall, a bend is a turn: its speed would carry it on over)
	const plan::Step &s = m_steps[m_to], &after = m_steps[m_to + 1];
	if (after.guessed) // it stops before that, to look
		return true;
	return turned(yawTo(was, at), yawTo(at, next)) > (s.edged || after.edged ? SWERVES : ALIGNED) || (s.edged && after.how != How::Walk);
}

Walker::Stepped Walker::step(const State &now, float dt)
{
	Stepped out;
	out.keys.yaw = m_yaw;
	m_used = std::max(0.0f, m_used - dt);
	if (m_steps.empty()) {
		m_yaw = now.yaw;
		if (now.busy)
			return held(now, dt);
		out.is = Is::Done;
		return out;
	}
	while (there(now)) {
		if (m_to + 1 == m_steps.size()) {
			out.is = Is::Done;
			return out;
		}
		m_to++;
		m_nearest = 1e9f;
		m_since = 0;
		m_back = false;
	}
	if (now.busy)
		return held(now, dt);
	m_hung = 0;
	const plan::Step &s = m_steps[m_to];
	if (!m_set_off)
		m_set_off = now.foot;
	// (a jump, a leap or a drop is timed from its node's own edge)
	const v3f to = s.at.foot(), from = m_to == 0 || (m_to == 1 && s.how == How::Walk && !s.guessed) ? *m_set_off : m_steps[m_to - 1].at.foot();
	const float across = flat(now.foot, to);
	if (across > 0.05f)
		m_yaw = yawTo(now.foot, to);
	Keys &keys = out.keys;
	keys.yaw = m_yaw;

	// getting on, or not
	const float away = (to - now.foot).getLength();
	if (away < m_nearest - NEARER) {
		m_nearest = away;
		m_since = 0;
	} else if (!now.busy) {
		m_since += dt;
	}
	if ((now.foot - m_here).getLength() > MOVES_ON || now.busy) {
		m_here = now.foot;
		m_stood = 0;
	} else {
		m_stood += dt;
	}
	const bool unseen = s.guessed && across < UNSEEN && now.ground;
	if (m_since > (unseen ? LOOKS : PATIENCE[(int)s.how]) || (m_stood > STANDS && !unseen)) {
		m_stood = 0;
		out.is = Is::Stuck;
		return out;
	}
	const v3f way(to.X - from.X, 0, to.Z - from.Z), at(now.foot.X - from.X, 0, now.foot.Z - from.Z);
	const float far = way.getLength();
	const float went_by = far > 0.01f ? at.dotProduct(way) / far : 0;
	const float along = std::clamp(went_by, 0.0f, far);
	const float astray = far > 0.01f ? (at - way * (along / far)).getLength() : at.getLength();
	if (astray > ASTRAY || now.foot.Y < std::min(from.Y, to.Y) - FALLEN) {
		out.is = Is::Lost;
		return out;
	}

	keys.pitch = GLANCE;
	// never onto ground it hasn't seen: it stops short and looks at it, and the route's found again by what it sees
	if (unseen) {
		// (from the middle of a ledge, its own edge hides the foot of it)
		const float pace = far > 0.01f ? now.velocity.dotProduct(way) / far : 0;
		keys.ahead = m_since > FROM_THERE && astray < ASIDE && went_by + pace * pace / (2 * m_able.brakes) + pace * dt < BRINK - 0.03f;
		keys.pitch = std::clamp(std::atan2(now.foot.Y + EYE - to.Y, std::max(across, 0.3f)), -1.2f, 1.3f);
		// (standing off to a side of its own footing, it goes to the middle of that first: it looks over from there)
		if (m_since > FROM_THERE && astray >= ASIDE && went_by < BRINK && flat(now.foot, from) > 0.05f) {
			keys.yaw = yawTo(now.foot, from);
			keys.ahead = pace < CAREFUL;
		}
		out.unsure = true;
		return out;
	}
	keys.ahead = true;
	// a turn is made before it's gone by: at an edge, its speed would carry it over
	const float pace = std::hypot(now.velocity.X, now.velocity.Z);
	if (now.ground && pace > 1 && turned(yawTo(v3f(), now.velocity), m_yaw) > ALIGNED)
		keys.ahead = false;
	// (going straight along its way it's as sure of its feet there as anywhere: it's off it, or curving, that's over the edge;
	// or going down, where at a run it's off the ground at each dip, and nothing it presses in the air stops it)
	const bool wanders = from.Y - to.Y > DIPS * std::max(far, 1.0f) || astray > WANDERS || (pace > 0.5f && turned(yawTo(v3f(), now.velocity), yawTo(from, to)) > SWERVES);
	if (now.ground && s.how == How::Walk && s.edged && wanders && pace > CAREFUL)
		keys.ahead = false;
	if (now.ground && s.how == How::Walk && turns() && pace > 1 && pace * pace / (2 * m_able.brakes) + pace * 2 * dt > across)
		keys.ahead = false;
	m_up = now.ground ? 0 : m_up + dt;
	Going g{ .left = far - went_by, .along = went_by, .pace = far > 0.01f ? now.velocity.dotProduct(way) / far : 0, .sound = astray < ASIDE, .far = far,
		.brink = m_to > 0 && m_steps[m_to - 1].edged, .run_up = from };
	if (m_to > 0 && far > 0.01f)
		g.run_up = m_steps[m_to - 1].at.foot() - way / far * BEHIND;
	// (held where it is, what it's pushing at isn't a way it's going)
	g.sound = m_stood > HELD ? astray < 2 * ASIDE : g.sound && (pace < 0.3f || turned(yawTo(v3f(), now.velocity), yawTo(from, to)) < 0.3f);
	if (now.climbing && !now.ground && s.how != How::Climb && to.Y > now.foot.Y + 0.02f) {
		keys.jump = true; // off a ladder's top: up it till it's over the edge, going at it
		return out;
	}
	// in a notch: no stepping back in there, so it's pushed at and hopped out of, the way it's going
	if (m_stood > WEDGED && !s.edged && (now.ground || now.velocity.Y > 0.1f) && (s.how == How::Walk || s.how == How::Jump)) {
		keys.ahead = true;
		keys.jump = !now.ground || std::fmod(m_stood, HOP) > HOP / 2;
		return out;
	}
	switch (s.how) {
	case How::Walk:
		m_running = s.runs && g.sound && keys.ahead && now.ground && clear(g.left) > (m_running ? RUNS_TO : RUNS_FROM);
		keys.run = m_running;
		if (now.ground && m_stood > HOPS && to.Y > now.foot.Y + 0.1f)
			m_leaps_at = s.at.node;
		if (m_leaps_at == s.at.node && far < 1.5f)
			jump(now, g, to.Y - now.foot.Y, keys);
		break;
	case How::Jump:
		jump(now, g, to.Y - now.foot.Y, keys);
		break;
	case How::Leap:
		leap(now, g, to.Y - now.foot.Y, keys);
		break;
	case How::Drop:
		drop(now, g, from.Y - to.Y, keys);
		break;
	case How::Haul:
		haul(now, g, to.Y - now.foot.Y, dt, keys);
		break;
	case How::Climb:
		keys.jump = to.Y > now.foot.Y;
		// (going down, off the edge first: by its heels on it, it's held up)
		keys.ahead = across > (keys.jump ? 0.2f : now.ground ? 0.1f : 0.4f);
		keys.crouch = now.climbing && !keys.jump; // (held, or it stays where it hangs)
		break;
	case How::Swim:
		keys.jump = now.swimming;
		break;
	case How::Door: {
		const v3f leaf = v3f::from(s.door);
		if (m_used <= 0 && flat(now.foot, leaf) < DOOR_REACH) {
			keys.yaw = yawTo(now.foot, leaf);
			keys.use = s.door;
			keys.ahead = false;
			m_used = DOOR_AGAIN;
			out.opened = true;
		}
		break;
	}
	}
	return out;
}

float Walker::clear(float left) const
{
	for (size_t i = m_to + 1; i < m_steps.size() && m_steps[i].runs; i++) {
		const v3f was = m_steps[i >= 2 ? i - 2 : 0].at.foot(), at = m_steps[i - 1].at.foot(), next = m_steps[i].at.foot();
		if (i >= 2 && turned(yawTo(was, at), yawTo(at, next)) > SWERVES)
			break;
		left += flat(at, next);
	}
	return left;
}

Walker::Stepped Walker::held(const State &now, float dt)
{
	Stepped out;
	out.keys.yaw = m_yaw; // (a jump pressed while it's hauling is its next move, and that's a kick off the wall)
	m_here = now.foot;
	m_stood = 0;
	if ((now.foot - m_hung_at).getLength() > 0.02f) {
		m_hung_at = now.foot;
		m_hung = 0;
		return out;
	}
	m_hung += dt;
	out.keys.jump = m_hung > HANGS && m_hung < HANGS + PULLS / 2;
	out.keys.crouch = m_hung > HANGS + PULLS;
	return out;
}

void Walker::jump(const State &now, const Going &g, float rise, Keys &keys)
{
	if (now.swimming) {
		keys.jump = true;
		return;
	}
	if (!now.ground) {
		keys.jump = now.velocity.Y > 0.1f; // held all the way up: let go, it's cut short
		return;
	}
	if (rise < 0.1f)
		return; // it's up: only to walk on
	const std::optional<Flight> f = flight(m_able, rise + 0.08f);
	if (!f)
		return;
	const float room = g.left - WALL;
	// beside a fall there's one safe place to run up from, on its own node behind the middle: gone to, not backed toward
	if (m_back && g.brink) {
		// (far enough back is there: a wall beside it may keep it off the middle)
		if (g.along < ON_SPOT - BEHIND || m_stood > HELD) {
			m_back = false;
		} else {
			keys.yaw = yawTo(now.foot, g.run_up);
			keys.ahead = std::hypot(now.velocity.X, now.velocity.Z) < CREEPS;
			return;
		}
	}
	if (m_back && room >= RUN_UP)
		m_back = false;
	const bool clears = room >= g.pace * f->up, lands = g.pace * f->down >= g.left - SHORT && g.pace * f->down <= g.left + OVER;
	if (!m_back && g.sound && clears && lands) {
		keys.jump = true;
		return;
	}
	// too near to clear it at this pace: stopped, and back
	if (!clears && !m_back)
		m_back = true;
	if (m_back || g.pace * f->down > g.left + OVER) {
		keys.ahead = false;
		keys.back = m_back && g.pace > -1;
	}
}

void Walker::leap(const State &now, const Going &g, float rise, Keys &keys)
{
	if (!now.ground) {
		keys.jump = now.velocity.Y > 0.1f;
		return;
	}
	const std::optional<Flight> f = flight(m_able, rise + 0.02f);
	if (!f || g.left < 0.6f)
		return;
	const float lands = g.pace * f->down - g.left; // past the middle of where it's going
	const bool dash = g.far > m_able.leap + 0.5f;
	keys.run = dash;
	// a longer one's from a run: back for it first, unless it's come at it going already
	if (dash && !m_back && g.along > -RUNWAY / 2 && g.pace < m_able.walk * 0.9f)
		m_back = true;
	if (m_back && g.along <= (dash ? -RUNWAY : -0.1f))
		m_back = false;
	if (!m_back && g.sound && std::fabs(lands) < NEAR && g.along > -0.45f && g.along < EDGE - 0.1f) {
		keys.jump = true;
		return;
	}
	// at the edge and not off yet, or too fast for so short a gap
	if (g.along > EDGE - 0.2f)
		m_back = true;
	if (m_back || lands > 0) {
		keys.ahead = false;
		keys.back = m_back && g.pace > -1;
	}
}

void Walker::drop(const State &now, const Going &g, float fall, Keys &keys) const
{
	if (!now.ground || g.along > 1)
		return;
	// off the edge no faster than comes down by its foot: nothing it presses in the air slows it
	const float falling = std::sqrt(2 * std::max(fall, 0.1f) / m_able.gravity);
	const float most = std::clamp((g.along + g.left + OVER - EDGE) / falling, 0.6f, m_able.walk);
	if (g.along > EDGE - 1.2f && g.pace > most)
		keys.ahead = false;
}

void Walker::haul(const State &now, const Going &g, float lip, float dt, Keys &keys)
{
	if (now.ground) {
		// up to the wall, facing it, and off the ground
		keys.jump = m_threw = g.left < WALL + 0.12f && g.sound;
		return;
	}
	// a second press, up there, is its hands going for the edge (movement's Mover: a jump held isn't). Only off a jump of its
	// own, with the edge to hand: beside a wall with none, that press kicks it off backwards
	const bool to_hand = lip > HANDS_FROM && lip < HANDS_TO && g.left < WALL + 0.3f;
	keys.jump = m_threw && (m_up < SECOND - dt || (m_up > SECOND && to_hand));
}

Shut Walker::between(const State &now) const
{
	const v3s16 to = m_steps[m_to].at.node;
	const v3s16 from = m_to > 0 ? m_steps[m_to - 1].at.node : nodeOf(now.foot + v3f(0, 0.05f, 0));
	// along a straight, the pair of nodes it's at, not the ends
	if (m_steps[m_to].how == How::Walk && std::max(std::abs(to.X - from.X), std::abs(to.Z - from.Z)) > 1) {
		const v3s16 here = nodeOf(now.foot + v3f(0, 0.05f, 0));
		const v3f way = v3f(to.X - now.foot.X, 0, to.Z - now.foot.Z);
		const float k = std::max(std::fabs(way.X), std::fabs(way.Z));
		if (k > 0.01f)
			return { here, here + v3s16((s16)std::lround(way.X / k), 0, (s16)std::lround(way.Z / k)) };
	}
	return { from, to };
}

float Walker::left(const v3f &foot) const
{
	if (m_steps.empty())
		return 0;
	float sum = (m_steps[m_to].at.foot() - foot).getLength();
	for (size_t i = m_to + 1; i < m_steps.size(); i++)
		sum += (m_steps[i].at.foot() - m_steps[i - 1].at.foot()).getLength();
	return sum;
}

} // namespace navigate
