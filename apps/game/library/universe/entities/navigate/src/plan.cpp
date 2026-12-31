#include "library/universe/entities/navigate/src/plan.h"

#include <algorithm>
#include <cmath>
#include <queue>
#include <set>

namespace navigate {

bool Goal::met(const v3f &foot) const
{
	return std::hypot(foot.X - at.X, foot.Z - at.Z) <= within && (!height || std::fabs(foot.Y - at.Y) <= *height);
}

bool Goal::met(const Place &place) const
{
	constexpr float SHORT = 0.35f; // the walker's REACHED
	const v3f foot = place.foot();
	const bool own = place.node.X == nodeOf(at).X && place.node.Z == nodeOf(at).Z;
	return (own || std::hypot(foot.X - at.X, foot.Z - at.Z) <= within - SHORT) && (!height || std::fabs(foot.Y - at.Y) <= *height);
}

namespace plan {

namespace {

// What it'll go round by, s, to not be down where there's no way back.
constexpr float ROUND_ABOUT = 40;
// × what a step along the way it's already on costs: plans a second apart see a little more each, and two ways that are
// all but as good would have it turning back and forth between them.
constexpr float KEEPS = 0.8f;
// Places looked at for the best way before it's any way, and how far from the best that may be.
constexpr int BEST = 12000;
constexpr float EAGER = 2;

struct Node
{
	Place at;
	float cost = 0;
	int before = -1;
	How how = How::Walk;
	bool guessed = false, final = false, done = false;
	v3s16 door{ 0, 0, 0 };
};

// The nodes found so far, by place: open addressing, sized for the search.
class Found
{
public:
	Found() : m_slots(1 << 12, -1) { nodes.reserve(1 << 11); }
	// The node at `p`, new (its cost none yet) if it wasn't found.
	int at(v3s16 p, bool &made)
	{
		if (nodes.size() * 2 >= m_slots.size())
			grow();
		size_t i = hash(p) & (m_slots.size() - 1);
		while (m_slots[i] >= 0 && nodes[m_slots[i]].at.node != p)
			i = (i + 1) & (m_slots.size() - 1);
		made = m_slots[i] < 0;
		if (made) {
			m_slots[i] = (int)nodes.size();
			nodes.emplace_back().at.node = p;
		}
		return m_slots[i];
	}
	std::vector<Node> nodes;

private:
	static size_t hash(v3s16 p)
	{
		u64 k = (u64(u16(p.X)) << 32) | (u64(u16(p.Y)) << 16) | u16(p.Z);
		k *= 0x9E3779B97F4A7C15ull;
		return k ^ (k >> 29);
	}
	void grow()
	{
		m_slots.assign(m_slots.size() * 2, -1);
		for (int n = 0; n < (int)nodes.size(); n++) {
			size_t i = hash(nodes[n].at.node) & (m_slots.size() - 1);
			while (m_slots[i] >= 0)
				i = (i + 1) & (m_slots.size() - 1);
			m_slots[i] = n;
		}
	}
	std::vector<int> m_slots;
};

// The least it could take from `at` to the goal, s: straight across at a walk, and the climb left.
float least(const v3f &at, const Goal &goal, const Able &able);
// The way by all its moves, or by those it could undo.
enum class Moved : u8 { Any, Undone };
// The best way there; or, `eager`, whatever's found making straight for it: worse by EAGER at the most, and far sooner.
enum class Looks : u8 { Best, Eager };
Route search(const Window &ground, const Ask &ask, Moved by, Looks looks, bool &final);
// The best way, or where that takes too much looking for, an eager one.
Route found(const Window &ground, const Ask &ask, Moved by, bool &final);
// Steps on a straight that needs none of them, left out.
std::vector<Step> straightened(const Moves &moves, std::vector<Step> steps);

} // namespace

Route route(const Window &ground, const Ask &ask)
{
	bool final = false;
	Route out = found(ground, ask, Moved::Any, final);
	if (out.end != Route::End::Guesses || !final)
		return out;
	// down where it can't get back from, for what it only takes to be there: not while there's a way of finding out that it can
	Route undone = found(ground, ask, Moved::Undone, final);
	undone.looked += out.looked;
	if (undone.arrives() && undone.cost < out.cost + ROUND_ABOUT)
		return undone;
	out.looked = undone.looked;
	return out;
}

namespace {

Route found(const Window &ground, const Ask &ask, Moved by, bool &final)
{
	Ask best = ask;
	best.most = std::min(ask.most, BEST);
	Route out = search(ground, best, by, Looks::Best, final);
	if (out.end != Route::End::Cut || best.most == ask.most)
		return out;
	const int looked = out.looked;
	out = search(ground, ask, by, Looks::Eager, final);
	out.looked += looked;
	return out;
}

Route search(const Window &ground, const Ask &ask, Moved by, Looks looks, bool &final)
{
	const float eager = looks == Looks::Eager ? EAGER : 1;
	const Moves moves(ground, ask.able, ask.goal.crosses ? Moves::Edge::Crossed : Moves::Edge::Wall);
	Route out;
	const v3s16 in = nodeOf(ask.from + v3f(0, 0.05f, 0));
	std::optional<Place> start = moves.near(in);
	// where it stands is somewhere to stand, whatever its node's middle is like (a slope's edge, the side of a stair)
	const float up = (ask.from.Y - (in.Y - 0.5f)) * STEPS;
	if (ask.stands && (!start || std::abs(start->height() - (in.Y * STEPS + (int)up)) > STEPS * 3 / 4))
		start = Place{ in, (u8)std::clamp((int)up, 0, STEPS - 1) };
	if (moves.face(in)) {
		start = Place{ in, (u8)std::clamp((int)up, 0, STEPS - 1) };
		out.sliding = !ask.rests;
	}
	if (!start)
		return out;

	Found found;
	struct Open { float worth; float cost; int node; };
	const auto worse = [](const Open &a, const Open &b) { return a.worth > b.worth || (a.worth == b.worth && a.cost < b.cost); };
	std::priority_queue<Open, std::vector<Open>, decltype(worse)> open(worse);
	bool made;
	const int first = found.at(start->node, made);
	found.nodes[first].at = *start;
	open.push({ eager * least(start->foot(), ask.goal, ask.able), 0, first });

	int nearest = first, end = -1;
	float nearest_left = least(start->foot(), ask.goal, ask.able);
	std::vector<Move> ways;
	const std::set<v3s16> kept(ask.kept.begin(), ask.kept.end());
	while (!open.empty() && out.looked < ask.most) {
		const Open next = open.top();
		open.pop();
		if (found.nodes[next.node].done)
			continue;
		found.nodes[next.node].done = true;
		out.looked++;
		const Place at = found.nodes[next.node].at;
		const float left = least(at.foot(), ask.goal, ask.able);
		if (ask.goal.met(at)) {
			end = next.node;
			break;
		}
		if (left < nearest_left - 1e-3f) {
			nearest = next.node;
			nearest_left = left;
		}
		const bool on = kept.count(at.node) > 0;
		moves.from(at, ways, next.node == first && ask.rests ? Moves::Held::Rests : Moves::Held::ByGround);
		for (const Move &m : ways) {
			if (m.final && by == Moved::Undone)
				continue;
			if (std::find(ask.shut.begin(), ask.shut.end(), Shut{ at.node, m.to.node }) != ask.shut.end())
				continue;
			const float cost = found.nodes[next.node].cost + m.cost * (on && kept.count(m.to.node) ? KEEPS : 1);
			const int i = found.at(m.to.node, made);
			Node &n = found.nodes[i];
			if (!made && (n.done || n.cost <= cost))
				continue;
			n.at = m.to;
			n.cost = cost;
			n.before = next.node;
			n.how = m.how;
			n.door = m.door;
			n.guessed = m.guessed;
			n.final = m.final;
			open.push({ cost + eager * least(m.to.foot(), ask.goal, ask.able), cost, i });
		}
	}

	const int last = end >= 0 ? end : nearest;
	bool guessed = false;
	final = false;
	for (int i = last; i >= 0; i = found.nodes[i].before) {
		const Node &n = found.nodes[i];
		out.steps.push_back({ n.at, n.how, n.door, n.guessed, moves.edged(n.at) });
		guessed |= n.guessed;
		final |= n.final;
	}
	std::reverse(out.steps.begin(), out.steps.end());
	for (const Step &s : out.steps)
		out.nodes.push_back(s.at.node);
	out.cost = found.nodes[last].cost;
	const v3f foot = found.nodes[last].at.foot();
	out.left = v3f(foot.X - ask.goal.at.X, ask.goal.height ? foot.Y - ask.goal.at.Y : 0, foot.Z - ask.goal.at.Z).getLength();
	out.end = end >= 0 ? (guessed ? Route::End::Guesses : Route::End::Reaches) : open.empty() ? Route::End::Short : Route::End::Cut;
	out.steps = straightened(moves, std::move(out.steps));
	return out;
}

float least(const v3f &at, const Goal &goal, const Able &able)
{
	const float dx = std::max(0.0f, std::fabs(at.X - goal.at.X) - goal.within), dz = std::max(0.0f, std::fabs(at.Z - goal.at.Z) - goal.within);
	const float across = std::max(dx, dz) + 0.41421356f * std::min(dx, dz);
	// (up comes with going across, a node of one to a node of the other: only what's more than that is added; down is a fall)
	const float up = goal.height ? std::max(0.0f, goal.at.Y - at.Y - *goal.height) : 0;
	return across / able.walk + std::max(0.0f, up - across) / able.climb;
}

std::vector<Step> straightened(const Moves &moves, std::vector<Step> steps)
{
	constexpr size_t AHEAD = 16;
	// Run over, in a quarter of a node, sixteenths: up less than what trips it (movement's TRIP_RISE), and down no
	// steeper than its feet stay on.
	constexpr int RISES = 4, FALLS = 2;
	std::vector<Step> out;
	for (size_t i = 0; i < steps.size();) {
		out.push_back(steps[i]);
		size_t next = i + 1;
		for (size_t j = i + 2; j < steps.size() && j <= i + AHEAD && steps[j - 1].how == How::Walk && steps[j].how == How::Walk && !steps[j].guessed; j++)
			if (moves.straight(steps[i].at, steps[j].at))
				next = j;
		if (next > i + 1) // beside a fall anywhere along it, it is all along it
			for (size_t j = i + 1; j < next; j++)
				steps[next].edged |= steps[j].edged;
		if (next < steps.size() && steps[next].how == How::Walk && !steps[next].guessed && !steps[next].edged)
			if (const std::optional<Moves::Line> line = moves.straight(steps[i].at, steps[next].at))
				steps[next].runs = line->up <= RISES && line->down <= FALLS;
		i = next;
	}
	return out;
}

} // namespace

} // namespace plan

} // namespace navigate
