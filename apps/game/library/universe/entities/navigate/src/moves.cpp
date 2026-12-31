#include "library/universe/entities/navigate/src/moves.h"
#include "library/universe/entities/navigate/src/heights.h"

#include <algorithm>
#include <cmath>

namespace navigate {

namespace {

// Seconds a move takes over its distance, or is worth going round for.
constexpr float JUMPING = 0.5f, DROPPING = 0.25f, HARD = 0.8f, LEAPING = 1.6f, HAULING = 1.8f, OPENING = 0.9f, OUT_OF_WATER = 0.8f;
// A drop it couldn't jump back up, s for each node of it squared: what's down there may have no way out, and a person walks
// a good way round before jumping off something. A node down is a hop; two are worth 3 s of walking, five 19.
constexpr float NO_WAY_BACK = 0.75f;
constexpr float BY_STEEP = 0.25f; // up by a face too steep for it: its shoulder may catch on it
// A slope up this much a node (48°) is as steep as its feet hold on: the least riser on it stops it, as often as not.
constexpr int STEEPEST = 17;
constexpr float BY_STEEPEST = 3;
// Ground it hasn't seen, × what it'd be: enough to go round by what it knows when that's near.
constexpr float GUESSED = 1.6f;
// Across a corner of a slope that's walked, sixteenths: as steep, over a diagonal.
constexpr int SLOPES_ACROSS = 27;
// Half a node of a slope that's walked rises this at the most, sixteenths: 50°, and what rounding adds.
constexpr int SLOPES = 11;
// Up or down less than this, a steep face is crossed before it's slid down.
constexpr int LEVEL = 3;
constexpr float SLIDING = 1.2f; // s, and what it's worth to go round one
constexpr int SLID = 12;        // nodes across a slide's followed
// How far a slope may fall across a node and still be leapt onto, sixteenths.
constexpr int CATCHES = 10;
constexpr int RUNWAY = 2, EVEN = 2; // nodes behind it to run up over, and how level, sixteenths
constexpr float DASHING = 1.2f;     // s, going back for a run at it
constexpr float DIAGONAL = 1.41421356f;

// What it's worth not to fall so far, s.
float falling(int fall, const Able &able)
{
	const float nodes = fall / float(STEPS);
	return DROPPING + (fall > able.jump ? NO_WAY_BACK * nodes * nodes : 0) + (2 * able.gravity * nodes > able.hard * able.hard ? HARD : 0);
}

} // namespace

Able Able::pulled(float gravity) const
{
	Able a = *this;
	a.gravity = std::clamp(gravity, 0.5f, 30.0f);
	const float k = 9.81f / a.gravity;
	// a fall's speed goes as √(g·h); a leap's length as √(h/g) (a jump is a height, whatever the pull)
	a.drop = (int)std::min(a.drop * k, 40.0f * STEPS);
	a.leap = std::clamp((int)std::floor(a.leap * std::sqrt(k)), 2, 6);
	a.dash = std::clamp((int)std::floor(a.dash * std::sqrt(k)), a.leap, 9);
	return a;
}

void Moves::slide(const Place &at, v3s16 on, int foot, std::vector<Move> &out) const
{
	const int from = foot;
	for (int n = 0; n < SLID; n++) {
		const Cell &c = m_ground.at(on);
		// the way it falls away, a node on
		const int dx = c.sides[0] - c.sides[1], dz = c.sides[2] - c.sides[3], most = std::max(std::abs(dx), std::abs(dz));
		if (most == 0)
			return;
		const v3s16 next = on + v3s16((s16)std::lround((float)dx / most), 0, (s16)std::lround((float)dz / most));
		foot = std::min(foot, on.Y * STEPS + c.top + STEPS);
		const auto done = [&](const Place &to, bool guessed) {
			if (from - to.height() > m_able.drop)
				return;
			const float across = std::hypot(to.node.X - at.node.X, to.node.Z - at.node.Z);
			out.push_back({ to, How::Drop, (across / m_able.walk + SLIDING + falling(from - to.height(), m_able) + risk(to)) * (guessed ? GUESSED : 1), {}, guessed, !guessed && from - to.height() > m_able.jump });
		};
		std::optional<v3s16> face_on;
		for (int y = down(foot); !face_on; y--) {
			if (from - (y + 1) * STEPS > m_able.drop)
				return;
			const v3s16 p(next.X, y, next.Z);
			const Cell &there = m_ground.at(p);
			if (const std::optional<Place> to = stand(p); to && to->height() <= foot + m_able.step)
				return done(*to, !seen(*to));
			if (!there.known() || there.has(Cell::HARM))
				return;
			if (there.top > 0) {
				if (!there.has(Cell::STEEP))
					return; // a wall, or what it can't stand on: not a way to count on
				face_on = p;
			}
		}
		on = *face_on;
	}
}

void Moves::from(const Place &at, std::vector<Move> &out, Held held) const
{
	out.clear();
	if (const std::optional<v3s16> on = face(at.node); on && held == Held::ByGround) {
		slide(at, *on, at.height(), out);
		return;
	}
	for (int way = 0; way < 4; way++)
		across(at, way, out);
	for (int wx : { -1, 1 })
		for (int wz : { -1, 1 })
			diagonal(at, wx, wz, out);
	upright(at, out);
}

void Moves::across(const Place &at, int way, std::vector<Move> &out) const
{
	const int x = at.node.X + WAYS[way][0], z = at.node.Z + WAYS[way][1];
	const int foot = at.height(), most = foot + std::max(m_able.jump, m_able.haul);
	const bool swims = swimming(at);

	// the highest of: what's by its own side, what's by theirs, and where it'd stand, going up till all of it's clear
	int peak = foot;
	std::optional<Place> to;
	for (int again = 0; again < 4; again++) {
		const int was = peak;
		for (const std::optional<int> &edge : { over(at.node.X, at.node.Z, peak, most, way), over(x, z, peak, most, opposite(way)),
				over(x, z, peak, most, -1), over(at.node.X, at.node.Z, peak, most, -1) }) {
			if (!edge) {
				return;
			}
			peak = std::max(peak, *edge);
		}
		if (peak == was)
			break;
	}
	to = landing(x, z, peak, std::max(m_able.drop, peak - foot));
	const std::optional<v3s16> shut = door(at, way);
	// ground unseen may go up or down: not only level
	if (!m_ground.at(v3s16(x, at.node.Y, z)).known())
		for (int dy : { 1, -1 })
			if (const std::optional<Place> guess = stand(v3s16(x, at.node.Y + dy, z)); guess && !seen(*guess))
				out.push_back({ *guess, How::Walk, (1 / m_able.walk + JUMPING) * GUESSED, {}, true });
	if (!to) {
		if (!shut && !swims && peak == foot) {
			leap(at, way, out);
			// over the top of a face
			for (int y = down(foot); foot - (y + 1) * STEPS <= m_able.drop; y--) {
				const v3s16 p(x, y, z);
				const Cell &c = m_ground.at(p);
				if (!c.known() || c.has(Cell::HARM))
					break;
				if (c.top == 0)
					continue;
				if (c.has(Cell::STEEP))
					slide(at, p, foot, out);
				break;
			}
		}
		return;
	}
	// feet take each rise by itself: its own side, theirs, then where it stands (a flight of stairs is all halves)
	int rise = 0;
	const bool slope = sloped(at) && sloped(*to);
	for (int h = foot, i = 0; i < 3; i++) {
		const std::optional<int> next = i == 0 ? over(at.node.X, at.node.Z, h, most, way) : over(x, z, h, most, i == 1 ? opposite(way) : -1);
		if (!next)
			return;
		if (*next - h > (slope ? SLOPES : m_able.step))
			rise = std::max(rise, std::max(peak, to->height()) - foot); // one part of it's jumped: all of it is
		h = *next;
	}
	// a face too steep to walk up is jumped at, if what it goes up to is near enough
	const Cell &here = m_ground.at(at.up > 0 ? at.node : at.node - v3s16(0, 1, 0)), &there = m_ground.at(to->up > 0 ? to->node : to->node - v3s16(0, 1, 0));
	if (to->height() - foot > LEVEL && (here.steepBy(way) || there.steepBy(opposite(way))))
		rise = std::max({ rise, peak - foot, m_able.step + 1 });
	const float catches = (to->height() > foot && (here.steep || there.steep) ? BY_STEEP : 0) + (slope && to->height() - foot > STEEPEST ? BY_STEEPEST : 0);
	// hanging on a ladder there's nothing to jump from: it's climbed to its top first
	if (rise > m_able.step && at.up == 0 && m_ground.at(at.node - v3s16(0, 1, 0)).known() && m_ground.at(at.node - v3s16(0, 1, 0)).top < STEPS && !swims &&
			(m_ground.at(at.node).has(Cell::CLIMB) || m_ground.at(at.node - v3s16(0, 1, 0)).has(Cell::CLIMB)))
		return;
	const int fall = peak - to->height();
	Move m{ *to, How::Walk, 1 / m_able.walk };
	m.guessed = !seen(*to);
	if (shut) {
		m.how = How::Door;
		m.door = *shut;
		m.cost += OPENING;
	} else if (swims || swimming(*to)) {
		if (rise > m_able.jump)
			return;
		m.how = How::Swim;
		m.cost = 1 / m_able.swim + (peak > foot ? OUT_OF_WATER : 0);
	} else if (rise > m_able.jump) {
		// its hands want a whole edge: what's cut or sloped it may slip from
		if (to->up != 0 || to->height() != peak || foot % STEPS != 0)
			return;
		m.how = How::Haul;
		m.cost += HAULING;
	} else if (rise > m_able.step) {
		m.how = How::Jump;
		m.cost += JUMPING;
	} else if (fall > (slope ? 2 * SLOPES : m_able.step)) {
		m.how = How::Drop;
		m.cost += falling(fall, m_able);
		m.final = fall > m_able.haul && !m.guessed; // (one it can't see the bottom of is looked down first)
	}
	m.cost += risk(*to) + catches;
	if (m.guessed)
		m.cost *= GUESSED;
	out.push_back(m);
	// a gap narrow enough to jump is often better than its bottom
	if (m.how == How::Drop && fall > STEPS && peak == foot)
		leap(at, way, out);
}

void Moves::diagonal(const Place &at, int wx, int wz, std::vector<Move> &out) const
{
	if (swimming(at))
		return;
	const v3s16 p = at.node;
	const int foot = at.height();
	// over a slope its feet follow the ground: it's how steep it is that stops them, not how far up the next node's middle is
	const bool slopes = sloped(at);
	const int most = slopes ? SLOPES_ACROSS : m_able.step;
	// the corners it passes: neither a wall nor a drop
	const int ways[2] = { wx < 0 ? 0 : 1, wz < 0 ? 2 : 3 };
	int peak = foot;
	bool dips = false;
	for (const auto &[x, z] : { std::pair<int, int>{ p.X + wx, p.Z }, { p.X, p.Z + wz } }) {
		const std::optional<Place> beside = landing(x, z, foot + most, 2 * most);
		if (!beside || swimming(*beside) || (most > m_able.step && !sloped(*beside)))
			return;
		dips |= std::abs(beside->height() - foot) > m_able.step;
		for (int side = -1; side < 4; side++) {
			const std::optional<int> clear = over(x, z, foot, foot + most, side);
			if (!clear)
				return;
			peak = std::max(peak, *clear);
		}
		if (m_ground.at(v3s16(x, p.Y, z)).has(Cell::DOOR) || m_ground.at(v3s16(x, p.Y, z)).has(Cell::HARM))
			return;
	}
	const std::optional<Place> to = landing(p.X + wx, p.Z + wz, foot + most, 2 * most);
	if (!to || swimming(*to) || std::abs(to->height() - foot) > (sloped(*to) ? most : m_able.step))
		return;
	const Cell &here = m_ground.at(at.up > 0 ? p : p - v3s16(0, 1, 0)), &there = m_ground.at(to->up > 0 ? to->node : to->node - v3s16(0, 1, 0));
	if (to->height() - foot > LEVEL)
		for (const int way : ways)
			if (here.steepBy(way) || there.steepBy(opposite(way)))
				return;
	for (int i = 0; i < 2; i++)
		if (!over(p.X, p.Z, peak, foot + most, ways[i]) || !over(p.X + wx, p.Z + wz, peak, foot + most, opposite(ways[i])))
			return;
	if (m_ground.at(to->node).has(Cell::DOOR) || m_ground.at(p).has(Cell::DOOR))
		return;
	// middles alone don't say there's no dip between them: what's more than a step is followed over
	if (slopes && (dips || std::abs(to->height() - foot) > m_able.step) && !straight(at, *to))
		return;
	Move m{ *to, How::Walk, DIAGONAL / m_able.walk + risk(*to) + (to->height() > foot && (here.steep || there.steep) ? BY_STEEP : 0) };
	m.guessed = !seen(*to);
	if (m.guessed)
		m.cost *= GUESSED;
	out.push_back(m);
}

void Moves::leap(const Place &at, int way, std::vector<Move> &out) const
{
	const int foot = at.height(), clear = foot + STEPS; // what it goes over at the top of the jump
	if (!over(at.node.X, at.node.Z, clear, clear, -1) || m_ground.at(at.node).has(Cell::WATER))
		return;
	const int most = m_able.dash > m_able.leap && runway(at, way) ? m_able.dash : m_able.leap;
	for (int n = 1; n <= most; n++) {
		const int x = at.node.X + WAYS[way][0] * n, z = at.node.Z + WAYS[way][1] * n;
		const Cell &c = m_ground.at(v3s16(x, at.node.Y, z));
		if (!c.known() || c.has(Cell::HARM | Cell::DOOR))
			return; // never into the dark
		// room for all of it, from its feet as they left to its head at the top
		for (int side : { opposite(way), -1, way })
			if (n < most && !over(x, z, foot, foot + m_able.step, side))
				return;
		if (!over(x, z, clear, clear, -1))
			return;
		if (n < 2)
			continue;
		// a longer one lands no higher than it left
		const int up = n <= 2 ? m_able.step : 0;
		const std::optional<Place> to = landing(x, z, foot + up, up + 2 * STEPS);
		if (!to || swimming(*to) || !seen(*to))
			continue; // (nor onto ground it only takes to be there: a leap isn't stopped short to look)
		const Cell &on = m_ground.at(to->up > 0 ? to->node : to->node - v3s16(0, 1, 0));
		if (const auto [low, high] = std::minmax_element(on.sides.begin(), on.sides.end()); on.has(Cell::SLOPE) && (on.steep || *high - *low > CATCHES))
			continue; // it comes down on the edge of it as often as its middle, and off that
		out.push_back({ *to, How::Leap, n / m_able.walk + LEAPING + (n > m_able.leap ? DASHING : 0) + risk(*to) });
		return;
	}
}

bool Moves::runway(const Place &at, int way) const
{
	for (int n = 1; n <= RUNWAY; n++) {
		const int x = at.node.X - WAYS[way][0] * n, z = at.node.Z - WAYS[way][1] * n;
		const std::optional<Place> on = landing(x, z, at.height() + EVEN, 2 * EVEN);
		if (!on || !seen(*on) || swimming(*on) || m_ground.at(on->node).has(Cell::DOOR))
			return false;
	}
	return true;
}

void Moves::upright(const Place &at, std::vector<Move> &out) const
{
	const Cell &here = m_ground.at(at.node);
	for (int dy : { 1, -1 }) {
		const v3s16 p = at.node + v3s16(0, dy, 0);
		const Cell &there = m_ground.at(p);
		const bool climbs = here.has(Cell::CLIMB) || (dy < 0 && there.has(Cell::CLIMB));
		if (!climbs)
			continue;
		if (const std::optional<Place> to = stand(p))
			out.push_back({ *to, How::Climb, 1 / m_able.climb });
	}
}

} // namespace navigate
