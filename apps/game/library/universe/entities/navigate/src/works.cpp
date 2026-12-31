#include "library/universe/entities/navigate/src/works.h"
#include "library/universe/entities/navigate/src/heights.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <queue>

namespace navigate::works {

namespace {

constexpr float HANDLING = 0.4f; // s more for each block dug: turned to, and what falls of it
constexpr float FILLING = 2.0f;  // s a block put down takes
constexpr float JUMPED = 0.5f;
constexpr float GUESSED = 0.3f;  // s more for room it hasn't seen, taken to be there: a body that can't dig looks when it gets there
constexpr int DIRS[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
constexpr v3s16 ROUND[5] = { { 0, 1, 0 }, { -1, 0, 0 }, { 1, 0, 0 }, { 0, 0, -1 }, { 0, 0, 1 } };

struct Step
{
	Place to;
	float cost = 0;
	Work work{};
	int digs() const { return (int)work.clear.size(); }
	int builds() const { return work.fill != Work::Fill::None; }
};

// The moves that need the ground changed: whole nodes, a body two of them tall. Where it is counts as clear: it got there.
class Making
{
public:
	Making(const Window &ground, const May &may, float walk) : m_ground(ground), m_may(may), m_walk(walk) {}

	// `builds`: put down on the way here; `held`: the last of them is what it stands on, which the ground seen hasn't got.
	void from(const Place &at, int builds, bool held, std::vector<Step> &out) const
	{
		const v3s16 n = at.node;
		const v3s16 up(0, 1, 0);
		const bool may_build = builds < m_may.builds;
		const bool stands = held || solid(n - up);
		for (const auto &d : DIRS) {
			const v3s16 to = n + v3s16(d[0], 0, d[1]);
			if (std::optional<Step> s = cleared(at, { to + up, to }, { to })) {
				if (bears(to - up, *s))
					out.push_back(*s);
				else if (may_build && open(to - up) && stands)
					out.push_back(filled(*s, Work::Fill::Beside, to - up));
			}
			if (std::optional<Step> s = cleared(at, { n + up * 2, to + up * 2, to + up }, { to + up })) {
				s->cost += JUMPED;
				if (bears(to, *s))
					out.push_back(*s);
				else if (may_build && open(to) && solid(to - up))
					out.push_back(filled(*s, Work::Fill::Ahead, to));
			}
			if (solid(to - up * 2))
				if (std::optional<Step> s = cleared(at, { to + up, to, to - up }, { to - up }); s && bears(to - up * 2, *s))
					out.push_back(*s);
		}
		if (solid(n - up * 2) && !open(n - up))
			if (std::optional<Step> s = cleared(at, { n - up }, { n - up }))
				out.push_back(*s);
		if (may_build && open(n) && stands)
			if (std::optional<Step> s = cleared(at, { n + up * 2 }, { n + up }))
				out.push_back(filled(*s, Work::Fill::Under, n));
	}

private:
	bool solid(v3s16 p) const
	{
		const Cell &c = m_ground.at(p);
		return !c.known() || (c.top >= STEPS && !c.has(Cell::HARM | Cell::EDGE | Cell::STEEP));
	}
	// Ground to go on to: seen, unless it's come at by digging, when what's under is as likely rock as what's before.
	bool bears(v3s16 p, const Step &s) const { return solid(p) && (m_ground.at(p).known() || s.digs()); }
	bool open(v3s16 p) const
	{
		const Cell &c = m_ground.at(p);
		return c.known() && c.top == 0 && !c.has(Cell::HARM | Cell::WATER | Cell::EDGE);
	}
	// s to clear one; none: it can't be, or something would come in after it.
	std::optional<float> clears(v3s16 p) const
	{
		if (open(p))
			return 0.f;
		const Cell &c = m_ground.at(p);
		if (c.has(Cell::HARM | Cell::WATER | Cell::EDGE))
			return std::nullopt;
		for (const v3s16 &d : ROUND)
			if (const Cell &by = m_ground.at(p + d); by.known() && by.has(Cell::HARM | Cell::WATER))
				return std::nullopt;
		if (!c.known() && m_may.unseen <= 0)
			return GUESSED;
		const float takes = !c.known() ? m_may.unseen : c.what < m_may.digs.size() ? m_may.digs[c.what] : 0;
		return takes > 0 ? std::optional<float>(takes + HANDLING) : std::nullopt;
	}
	std::optional<Step> cleared(const Place &at, std::initializer_list<v3s16> nodes, const Place &to) const
	{
		Step s{ .to = to, .cost = 1 / m_walk };
		s.work.stand = at.foot();
		s.work.to = to.node;
		for (const v3s16 &p : nodes) {
			const std::optional<float> takes = clears(p);
			if (!takes)
				return std::nullopt;
			if (*takes > GUESSED)
				s.work.clear.push_back(p);
			s.cost += *takes;
		}
		return s;
	}
	static Step filled(Step s, Work::Fill how, v3s16 where)
	{
		s.work.fill = how;
		s.work.filled = where;
		s.cost += FILLING;
		return s;
	}

	const Window &m_ground;
	const May &m_may;
	float m_walk;
};

struct Node
{
	Place at;
	float cost = 0;
	int before = -1;
	int digs = 0, builds = 0;
	Work work{};
	bool works = false, done = false;
};

float least(const v3f &at, const Goal &goal, float walk)
{
	const float dx = std::max(0.f, std::fabs(at.X - goal.at.X) - goal.within), dz = std::max(0.f, std::fabs(at.Z - goal.at.Z) - goal.within);
	const float up = goal.height ? std::max(0.f, std::fabs(at.Y - goal.at.Y) - *goal.height) : 0;
	return std::max({ dx, dz, up }) / walk;
}

} // namespace

Way way(const Window &ground, const plan::Ask &ask, const May &may)
{
	const Moves moves(ground, ask.able, ask.goal.crosses ? Moves::Edge::Crossed : Moves::Edge::Wall);
	const Making making(ground, may, ask.able.walk);
	Way out;
	const v3s16 in = nodeOf(ask.from + v3f(0, 0.05f, 0));
	const Place start = moves.near(in).value_or(Place{ in });

	std::vector<Node> nodes{ { .at = start } };
	std::map<v3s16, int> found{ { start.node, 0 } };
	struct Open { float worth; int node; float cost; };
	const auto worse = [](const Open &a, const Open &b) { return a.worth > b.worth; };
	std::priority_queue<Open, std::vector<Open>, decltype(worse)> open(worse);
	open.push({ least(start.foot(), ask.goal, ask.able.walk), 0, 0 });
	const auto reach = [&](int from, const Place &to, float cost, const Step *made) {
		const auto [it, fresh] = found.try_emplace(to.node, (int)nodes.size());
		if (fresh)
			nodes.push_back({});
		Node &n = nodes[it->second];
		if (!fresh && (n.done || n.cost <= cost))
			return;
		const Node &f = nodes[from];
		n = { .at = to, .cost = cost, .before = from, .digs = f.digs + (made ? made->digs() : 0), .builds = f.builds + (made ? made->builds() : 0) };
		if (made && (made->digs() || made->builds())) {
			n.work = made->work;
			n.works = true;
		}
		open.push({ cost + least(to.foot(), ask.goal, ask.able.walk), it->second, cost });
	};

	int end = -1, nearest = 0, looked = 0;
	float near = 1e9f;
	std::vector<Move> walked;
	std::vector<Step> made;
	while (!open.empty() && looked < ask.most) {
		const Open next = open.top();
		open.pop();
		if (nodes[next.node].done)
			continue;
		nodes[next.node].done = true;
		looked++;
		const Place at = nodes[next.node].at;
		const float left = least(at.foot(), ask.goal, ask.able.walk);
		if (left < near)
			near = left, nearest = next.node;
		if (ask.goal.met(at)) {
			end = next.node;
			break;
		}
		moves.from(at, walked);
		for (const Move &m : walked)
			if (!m.guessed) // (what isn't seen is dug, as a guess: not walked, as another)
				reach(next.node, m.to, next.cost + m.cost, nullptr);
		made.clear();
		making.from(at, nodes[next.node].builds, nodes[next.node].work.fill != Work::Fill::None, made);
		for (const Step &s : made)
			reach(next.node, s.to, next.cost + s.cost, &s);
	}
	const Node &last = nodes[end >= 0 ? end : nearest];
	out.arrives = end >= 0;
	out.cost = last.cost;
	out.end = last.at.foot();
	out.digs = last.digs;
	out.builds = last.builds;
	out.left = near * ask.able.walk;
	for (int i = end >= 0 ? end : nearest; i > 0; i = nodes[i].before)
		if (nodes[i].works)
			out.first = nodes[i].work;
	return out;
}

} // namespace navigate::works
