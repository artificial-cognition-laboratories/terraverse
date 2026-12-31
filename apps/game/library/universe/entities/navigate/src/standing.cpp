// Where a body can be: what it stands on, what's in its way there, and what's beside it (moves.cpp: how it goes between).
#include "library/universe/entities/navigate/src/moves.h"
#include "library/universe/entities/navigate/src/heights.h"

#include <algorithm>
#include <cmath>

namespace navigate {

namespace {

// How far under a seen surface what's unseen is taken as more of it, nodes.
constexpr int DEEP = 10;
// What it's worth going round, s: to be beside what hurts, and beside a fall.
constexpr float BESIDE_HARM = 4, BESIDE_DEEP = 0.5f;
// And to count on a ledge nobody's seen, on the face of a cliff: open air's been seen right beside where it would be.
constexpr float LEDGE = 4;

} // namespace

std::optional<int> Moves::over(int x, int z, int foot, int most, int side) const
{
	// one node lower than its feet: what's there may stand up into them
	for (int y = down(foot) - 1; y * STEPS < foot + m_able.tall; y++) {
		const Cell &c = m_ground.at(v3s16(x, y, z));
		const int top = highest(c, side);
		if (!c.known() || top == 0 || c.has(Cell::DOOR))
			continue;
		const int solid = y * STEPS + top;
		if (solid <= foot || y * STEPS + c.from >= foot + m_able.tall)
			continue;
		foot = solid;
		if (foot > most)
			return std::nullopt;
		y = down(foot) - 2; // again from there, for what's over it
	}
	return foot;
}

std::optional<Place> Moves::stand(v3s16 p) const
{
	const Cell &c = m_ground.at(p);
	const Cell &below = m_ground.at(p - v3s16(0, 1, 0));
	if (c.has(Cell::HARM) || (below.has(Cell::HARM) && below.top > 0))
		return std::nullopt;
	if ((c.top > 0 && c.has(Cell::STEEP)) || (below.top >= STEPS && below.has(Cell::STEEP)))
		return std::nullopt;
	if (c.has(Cell::EDGE)) // (as high as it's gone into from: what's over it is the other grid's to say)
		return m_edge == Edge::Crossed ? std::optional(Place{ p, 0 }) : std::nullopt;
	if (!c.known() && buried(p))
		return std::nullopt;
	int up = 0;
	const bool stops = c.known() && c.top > 0 && !c.has(Cell::DOOR);
	if (stops && c.from == 0 && c.top < STEPS) {
		up = c.top;
	} else if (stops && c.from == 0) {
		return std::nullopt;
	} else if (below.known()) {
		if (below.top >= STEPS)
			up = below.top - STEPS;
		else if (!c.has(Cell::CLIMB) && !below.has(Cell::CLIMB)) {
			// in water, only at its top: what's under it is swum over
			if (!m_able.swims || !c.has(Cell::WATER) || m_ground.at(p + v3s16(0, 1, 0)).has(Cell::WATER))
				return std::nullopt;
		}
	}
	const Place at{ p, (u8)up };
	const std::optional<int> clear = over(p.X, p.Z, at.height(), at.height(), -1);
	if (!clear)
		return std::nullopt;
	// its head in what hurts, or under water: that's swum over, at its top
	if (m_ground.at(p + v3s16(0, 1, 0)).has(Cell::HARM | Cell::WATER))
		return std::nullopt;
	return at;
}

std::optional<Place> Moves::near(v3s16 p) const
{
	// under water, it's where it comes up
	for (int up = 0; up < SPAN && m_ground.at(p + v3s16(0, 1, 0)).has(Cell::WATER); up++)
		p.Y++;
	for (int ring = 0; ring <= 1; ring++)
		for (int dy : { 0, -1, 1, -2, 2, -3 })
			for (int dx = -ring; dx <= ring; dx++)
				for (int dz = -ring; dz <= ring; dz++)
					if (std::max(std::abs(dx), std::abs(dz)) == ring)
						if (const std::optional<Place> at = stand(p + v3s16(dx, dy, dz)))
							return at;
	return std::nullopt;
}

std::optional<Place> Moves::landing(int x, int z, int foot, int most) const
{
	for (int y = down(foot); y * STEPS + STEPS > foot - most; y--) {
		const v3s16 p(x, y, z);
		const std::optional<Place> at = stand(p);
		if (at && at->height() <= foot)
			return foot - at->height() <= most ? at : std::nullopt;
		const Cell &c = m_ground.at(p);
		if (c.has(Cell::HARM) || (c.top > 0 && y * STEPS + c.top <= foot))
			return std::nullopt; // it's what it'd fall on, and it can't be stood on
	}
	return std::nullopt;
}

std::optional<v3s16> Moves::face(v3s16 p) const
{
	const Cell &c = m_ground.at(p);
	if (c.top > 0)
		return c.has(Cell::STEEP) ? std::optional(p) : std::nullopt;
	p.Y--;
	const Cell &below = m_ground.at(p);
	return below.top >= STEPS && below.has(Cell::STEEP) ? std::optional(p) : std::nullopt;
}

bool Moves::buried(v3s16 p) const
{
	for (int up = 0; up < DEEP; up++, p.Y++)
		if (const Cell &c = m_ground.at(p); c.known())
			return up > 0 && c.top > 0 && c.has(Cell::OPAQUE);
	return false;
}

bool Moves::seen(const Place &at) const
{
	// (stood on within its own node, what's under that says nothing more: a slope's rock is never seen)
	return m_ground.at(at.node).has(Cell::EDGE) || (m_ground.at(at.node).known() && (at.up > 0 || m_ground.at(at.node - v3s16(0, 1, 0)).known()));
}

bool Moves::swimming(const Place &at) const
{
	return m_ground.at(at.node).has(Cell::WATER) && m_ground.at(at.node - v3s16(0, 1, 0)).top < STEPS && at.up == 0;
}

bool Moves::edged(const Place &at) const
{
	const int foot = at.height();
	for (int dx = -1; dx <= 1; dx++)
		for (int dz = -1; dz <= 1; dz++) {
			const v3s16 p = at.node + v3s16(dx, 0, dz);
			if ((dx == 0 && dz == 0) || !m_ground.at(p).known() || m_ground.at(p).has(Cell::EDGE) || !over(p.X, p.Z, foot + m_able.step, foot + m_able.step, -1))
				continue; // unseen, or a wall
			const std::optional<Place> on = landing(p.X, p.Z, foot + m_able.step, m_able.step + m_able.haul);
			if ((!on || !seen(*on)) && opens(p, foot))
				return true;
		}
	return false;
}

bool Moves::opens(v3s16 p, int foot) const
{
	// what's unseen nearer its feet than this is only that: not yet seen
	constexpr int SHALLOW = 20;
	for (p.Y = down(foot); (p.Y + 1) * STEPS > foot - m_able.haul; p.Y--) {
		const Cell &c = m_ground.at(p);
		if (!c.known())
			return foot - (p.Y + 1) * STEPS >= SHALLOW;
		if (c.top > 0)
			return c.has(Cell::STEEP); // a face: it slides on down it
	}
	return true;
}

std::optional<v3s16> Moves::door(const Place &at, int way) const
{
	// its leaf by the side it goes out by, or by the one it comes in by, or across the middle; a head's height or its feet's
	for (int dy : { 0, 1 }) {
		const v3s16 a = at.node + v3s16(0, dy, 0), b = a + v3s16(WAYS[way][0], 0, WAYS[way][1]);
		const Cell &ca = m_ground.at(a), &cb = m_ground.at(b);
		if (ca.has(Cell::DOOR) && ca.sides[way] > m_able.step)
			return a;
		if (cb.has(Cell::DOOR) && (cb.sides[opposite(way)] > m_able.step || cb.top > m_able.step))
			return b;
	}
	return std::nullopt;
}

float Moves::risk(const Place &to) const
{
	float r = 0;
	if (!seen(to))
		for (const auto &way : WAYS) {
			const v3s16 p = to.node + v3s16(way[0], 0, way[1]);
			const auto open = [&](v3s16 n) { const Cell &c = m_ground.at(n); return c.known() && c.top == 0 && !c.has(Cell::WATER | Cell::CLIMB | Cell::EDGE); };
			if (open(p) && open(p - v3s16(0, 1, 0)) && open(p - v3s16(0, 2, 0))) {
				r += LEDGE;
				break;
			}
		}
	for (const auto &way : WAYS) {
		const v3s16 p = to.node + v3s16(way[0], 0, way[1]);
		const Cell &beside = m_ground.at(p), &under = m_ground.at(p - v3s16(0, 1, 0));
		if (beside.has(Cell::HARM) || (under.has(Cell::HARM) && beside.top == 0))
			r += BESIDE_HARM;
		// a fall it wouldn't choose: nothing for a drop's height under the side
		else if (beside.known() && !beside.has(Cell::EDGE) && beside.top == 0 && under.known() && under.top == 0 && !under.has(Cell::WATER) && !under.has(Cell::CLIMB)) {
			bool deep = true;
			for (int d = 2; deep && d * STEPS <= m_able.drop; d++) {
				const Cell &c = m_ground.at(p - v3s16(0, d, 0));
				deep = c.known() && c.top == 0 && !c.has(Cell::WATER);
			}
			r += deep ? BESIDE_DEEP : 0;
		}
	}
	return r;
}

int Moves::surface(const Place &at, float dx, float dz) const
{
	// (its own node's, or the one under's, which stands up into it)
	const v3s16 on = m_ground.at(at.node).top > 0 ? at.node : at.node - v3s16(0, 1, 0);
	const Cell &c = m_ground.at(on);
	if (!c.has(Cell::SLOPE))
		return at.height();
	const float x = c.sides[dx < 0 ? 0 : 1] - c.top, z = c.sides[dz < 0 ? 2 : 3] - c.top;
	return on.Y * STEPS + (int)std::lround(c.top + 2 * (x * std::fabs(dx) + z * std::fabs(dz)));
}

std::optional<Moves::Line> Moves::straight(const Place &a, const Place &b) const
{
	Line line;
	const v3f from = a.foot(), to = b.foot();
	const v3f way(to.X - from.X, 0, to.Z - from.Z);
	const float far = way.getLength();
	if (far < 1e-3f)
		return line;
	const v3f along = way / far, side(along.Z, 0, -along.X);
	constexpr float EACH = 0.25f, HALF = 0.32f;
	// A slope's middle may be this much over where a line comes into its node, though its feet never go up more than a step.
	constexpr int MIDDLE = 14;
	int height = a.height(); // of the ground under the line, there
	for (float t = EACH; t < far + EACH; t += EACH) {
		const v3f at = from + along * std::min(t, far);
		int next = height;
		for (float s : { 0.0f, -HALF, HALF }) {
			const v3f p = at + side * s;
			const int x = (int)std::floor(p.X + 0.5f), z = (int)std::floor(p.Z + 0.5f);
			const std::optional<Place> on = landing(x, z, height + m_able.step + MIDDLE, 2 * (m_able.step + MIDDLE));
			if (!on || swimming(*on) || !seen(*on) || risk(*on) >= BESIDE_HARM)
				return std::nullopt;
			const float dx = p.X - x, dz = p.Z - z;
			const int ground = surface(*on, dx, dz);
			if (std::abs(ground - height) > m_able.step)
				return std::nullopt;
			const Cell &c = m_ground.at(on->node), &head = m_ground.at(on->node + v3s16(0, 1, 0)), &under = m_ground.at(on->node - v3s16(0, 1, 0));
			if (c.has(Cell::DOOR) || head.has(Cell::DOOR))
				return std::nullopt;
			const Cell &stood = c.top > 0 ? c : under;
			if (stood.has(Cell::SLOPE)) {
				// (its near sides only: the far one's face is another line's)
				if (stood.steepBy(dx < 0 ? 0 : 1) || stood.steepBy(dz < 0 ? 2 : 3))
					return std::nullopt;
			} else {
				// a wall along a side of a node (an open door's leaf, a pane) isn't at its middle: gone round, not cut across
				for (int i = 0; i < 4; i++)
					if (c.sides[i] > on->up + m_able.step || head.sides[i] > 0)
						return std::nullopt;
			}
			if (s == 0)
				next = ground;
		}
		line.up = std::max(line.up, next - height);
		line.down = std::max(line.down, height - next);
		height = next;
	}
	return std::abs(height - b.height()) <= m_able.step ? std::optional(line) : std::nullopt;
}

} // namespace navigate
