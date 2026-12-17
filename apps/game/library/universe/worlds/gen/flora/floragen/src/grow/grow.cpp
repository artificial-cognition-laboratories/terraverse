// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/grow/grow.h"
#include "library/universe/worlds/gen/flora/floragen/src/common/maths.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/voxels.h"
#include <algorithm>
#include <cstdint>
#include <deque>

namespace flora {

namespace {

const fix GOLDEN = ratio(239996, 100000); // radians: the turn that packs a rosette
const fix UP_PULL = R(6);                 // per voxel: how hard an upright stem straightens
const fix ARCH_PULL = R(5);               // and an arching one bows
const fix RISE_PULL = R(5);               // a branch turning up (or down) as it goes
const fix WIND_PULL = R(2);
const fix KINK = R(25);                   // a crooked axis's swing per voxel, at its most crooked
const fix CHILD_THINS = R(62);            // a branch's radius, of its parent's there
const fix SHORTEST = R(15);               // a branch's length where its crown makes it least, of its longest
const fix FOOT_SPREAD = R(12);            // how far apart stems from one foot start, of its height
const fix STEP = ONE;                     // an axis grows a voxel a step
// fruit borne along its twigs or on its old wood (borne()): every this many points, at most so many bunches, the
// chance at each by how freely it bears; a twig from this far along, old wood between these
const int32_t BEAR_EVERY = 3, MOST_BORNE = 400;
const fix ALONG_BEARS = R(40), OLD_BEARS_CHANCE = R(25), TWIG_BEARS_FROM = R(30);
const fix OLD_BEARS[2] = { R(8), R(75) };
const int32_t MOST_AXES = 2500, MOST_LEAVES = 9000;
const fix NARROWS = R(90);                // a plant's beams end where they've narrowed to this (Graph::narrows)
const fix ROOT_TIP = R(35);               // a root's radius where it meets the ground, of where it leaves
const fix ROOT_WOBBLE = R(30);
const int32_t FOOT_DROP = 2;              // blocks: a stem stands down to the lowest ground under its foot, this far at most            // how far a root strays from its even share round the stem, of that share

V turned(V d, fix around, fix angle);
leaf::Form formOf(const Traits &t);

class Grower
{
public:
	Grower(const Traits &t, uint32_t seed, const Ground &ground) : t(t), rng{ seed }, seed(seed), ground(ground) {}

	Graph grow();

private:
	const Traits &t;
	Rng rng;
	const uint32_t seed;
	const Ground &ground;
	Graph m_graph;
	int32_t m_tried = 0; // axes begun, the too-short included: what MOST_AXES counts
	// Axes waiting to grow, oldest first: a plant grows level by level, so when MOST_AXES runs out it's the finest
	// twigs that go, all over, never the top of the crown while the first branches are lavish.
	struct Pending
	{
		int32_t parent, joint, level;
		V at, dir;
		fix length, radius;
	};
	std::deque<Pending> m_pending;
	// how far from its foot an axis may reach sideways, voxels: what the generator grows into a chunk from its
	// neighbours (MOST_REACH, MOST_GROUND_REACH) less a leaf and a margin (sprint 140: a descended line can grow past
	// its kind's ranges, and a crown cut at a chunk's seam showed it)
	int64_t m_reach_most = 0;

	fix gene(Gene g) const { return t.gene(g); }
	int32_t count(Gene g) const { return roundInt(gene(g)); }
	fix crowned(fix along) const;
	fix flared(fix foot, fix along) const;
	fix groundAt(fix x, fix z) const;
	fix footOf(fix x, fix z, fix radius) const;
	void roots(fix height);
	void borne();
	void axis(int32_t parent, int32_t joint, int32_t level, V at, V dir, fix length, fix radius);
	void shed(int32_t on, V at, V axis, fix around, fix spread);
};

} // namespace

Graph graph(const Traits &traits, uint32_t seed, const Ground &ground)
{
	return Grower(traits, seed, ground).grow();
}

namespace {

Graph Grower::grow()
{
	m_graph.grain = t.grain;
	m_graph.woody = gene(Gene::Woody) >= HALF;
	m_graph.leaf = formOf(t);
	m_graph.flower = { gene(Gene::Raised) * t.grain, gene(Gene::Head) * t.grain };
	m_graph.fruit = { gene(Gene::Berry) * t.grain, gene(Gene::Hang), gene(Gene::FruitLong), gene(Gene::FruitPear), gene(Gene::FruitFlat),
		gene(Gene::FruitCurve), count(Gene::FruitRibs), std::max(1, count(Gene::Bunch)), gene(Gene::FruitStalk), gene(Gene::FruitCap),
		gene(Gene::FruitBlush), count(Gene::Bear) };
	const fix height = mul(gene(Gene::Height) * t.grain, rng.in(R(88), R(112)));
	{
		const int32_t most = gene(Gene::Height) >= toFix(3) ? MOST_REACH : MOST_GROUND_REACH;
		const fix leaf = mul(gene(Gene::Size), ONE + gene(Gene::Stalk)) + gene(Gene::Berry);
		m_reach_most = std::max<int64_t>(ONE, (int64_t)(toFix(most - 2) - leaf) * t.grain);
	}
	const int32_t stems = std::max(1, roundInt(gene(Gene::Stems)));
	const fix turn = rng.in(0, TWO_PI);
	// on a slope its stems set off square to the ground (downhill, +x) and the upright pull turns them to the sky:
	// a tree out of a bank curves up, a fern out of a wall hangs out then rises
	const V ground = unit(V{ t.slope, ONE, 0 }, { 0, ONE, 0 });
	for (int32_t k = 0; k < stems; k++) {
		const fix around = turn + (fix)(((int64_t)GOLDEN * k) % TWO_PI);
		fix s, c;
		sincos(around, s, c);
		// (the first in the middle; the rest round it, leaning out)
		const fix out = k ? mul(mul(height, FOOT_SPREAD), mul(gene(Gene::Splay), sqrt(div(toFix(k), toFix(stems))))) : 0;
		const fix lean = k || stems > 1 ? mul(gene(Gene::Splay), rng.in(R(60), ONE)) : mul(gene(Gene::Splay), R(15));
		const V dir = turned(ground, around, lean);
		const fix length = k ? mul(height, rng.in(R(70), ONE)) : height;
		const fix radius = maxx(mul(gene(Gene::Girth), height), R(30));
		// (it stands on the lowest ground under its foot, as much longer as it stands lower)
		const V foot{ mul(out, c), 0, mul(out, s) };
		const fix low = footOf(foot.x, foot.z, radius + mul(radius, gene(Gene::Flare)));
		m_pending.push_back({ -1, -1, 0, { foot.x, low, foot.z }, dir, length - low, radius });
	}
	while (!m_pending.empty()) {
		const Pending p = m_pending.front();
		m_pending.pop_front();
		axis(p.parent, p.joint, p.level, p.at, p.dir, p.length, p.radius);
	}
	roots(height);
	borne();
	m_graph.narrows = NARROWS;
	return std::move(m_graph);
}

// How long a branch is, by where it leaves its parent: the crown gene says where branches are longest.
fix Grower::crowned(fix along) const
{
	const fix peak = (gene(Gene::Crown) + ONE) / 2;
	// (falling to its least by the far end of the stem, no sooner: a cone's branches shorten all the way up, where at a
	// fixed fall its top quarter was stubs, a bare spike over a skirt; sprint 178)
	const fix fall = std::min(R(130), div(ONE - SHORTEST, std::max(peak, ONE - peak)));
	return maxx(SHORTEST, ONE - mul(fall, fabsx(along - peak)));
}

// A stem's radius `along` it, with its flare: `foot` more of the stem's radius at the foot (the flare gene's share),
// falling away (as a square, so a trunk swells out to its foot as it nears it) to none at FlareUp of the stem.
fix Grower::flared(fix foot, fix along) const
{
	const fix flare = gene(Gene::Flare), up = maxx(gene(Gene::FlareUp), R(1));
	if (flare <= 0 || along >= up)
		return 0;
	const fix left = ONE - div(along, up);
	return mul(mul(foot, flare), mul(left, left));
}

// The ground's height under (x, z), voxels (a column's, as the map's: x and z from the foot node's middle)
fix Grower::groundAt(fix x, fix z) const
{
	if (ground.reach == 0)
		return toFix(ground.heights[0]) * t.grain / 16;
	const auto column = [&](fix v) { return floorInt(div(v, toFix(t.grain)) + HALF); };
	return toFix(ground.at(column(x), column(z))) * t.grain / 16;
}

// The lowest ground under a stem's foot (a disc of `radius` voxels about (x, z)), but no lower than FOOT_DROP below
// the ground at its middle: past that its roots find the ground, not its stem
fix Grower::footOf(fix x, fix z, fix radius) const
{
	const fix middle = groundAt(x, z);
	fix low = middle;
	for (const fix dx : { -radius, 0, radius })
		for (const fix dz : { -radius, 0, radius })
			low = std::min(low, groundAt(x + dx, z + dz));
	return std::max(low, middle - toFix(FOOT_DROP * t.grain));
}

void Grower::axis(int32_t parent, int32_t joint, int32_t level, V at, V dir, fix length, fix radius)
{
	if (++m_tried > MOST_AXES || length < HALF)
		return;
	const int32_t self = (int32_t)m_graph.axes.size();
	m_graph.axes.push_back({ parent, joint, level, at, {} });
	const int32_t levels = count(Gene::Levels);
	const fix internode = maxx(mul(gene(Gene::Internode), length), STEP);
	const fix bare = level == 0 ? gene(Gene::Bare) : 0;
	const fix leafy_from = ONE - gene(Gene::Leafy);
	const fix kink = mul(gene(Gene::Wander), KINK);
	const fix upright = gene(Gene::Upright), rise = gene(Gene::Rise);
	const fix spiral = mul(gene(Gene::Spiral), TWO_PI);
	const int32_t per_node = std::max(1, count(Gene::PerNode)), leaves = count(Gene::Leaves);
	fix around = rng.in(0, TWO_PI), next = internode;
	const int32_t steps = std::max(1, roundInt(length));
	for (int32_t i = 1; i <= steps; i++) {
		const fix along = ratio(i, steps);
		// how it bends: up, over, with the wind, at random
		V pull{ mul(t.lean, WIND_PULL), 0, 0 };
		if (level == 0)
			pull.y = upright >= 0 ? mul(upright, UP_PULL) : -mul(mul(-upright, ARCH_PULL), along);
		else
			pull.y = mul(rise, RISE_PULL);
		pull = pull + V{ mul(kink, rng.in(-ONE, ONE)), mul(kink, rng.in(-ONE, ONE)) / 2, mul(kink, rng.in(-ONE, ONE)) };
		dir = unit(dir + pull, dir);
		at = at + scaled(dir, STEP);
		// (nothing grows into the ground; a stem may run as low as it stood)
		const fix floor = level == 0 ? std::min(groundAt(at.x, at.z), m_graph.axes[self].from.y) : groundAt(at.x, at.z);
		if (at.y < floor)
			at.y = floor;
		if (((int64_t)at.x * at.x + (int64_t)at.z * at.z) >> 16 > m_reach_most * m_reach_most >> 16)
			break; // (as far as it may reach: its tip's here)
		// (its flare's on the stem alone: what grows off it is as thick as the stem is past it)
		const fix here = mul(radius, ONE - mul(gene(Gene::Taper), along));
		m_graph.axes[self].points.push_back({ at, level == 0 ? here + flared(radius, along) : here });
		if (toFix(i) < next && i < steps)
			continue;
		next += internode;
		around += spiral + rng.in(-R(15), R(15));
		if (along < bare)
			continue;
		if (level < levels)
			for (int32_t k = 0; k < per_node; k++) {
				const V out = turned(dir, around + (fix)((int64_t)TWO_PI * k / per_node), gene(Gene::Angle));
				const fix reach = mul(mul(length, gene(Gene::Reach)), level == 0 ? crowned(along) : ONE - mul(along, R(60)));
				m_pending.push_back({ self, (int32_t)m_graph.axes[self].points.size() - 1, level + 1, at, out,
					mul(reach, rng.in(R(80), R(110))), maxx(mul(here, CHILD_THINS), R(10)) });
			}
		if (along >= leafy_from && t.leafing > 0)
			for (int32_t k = 0; k < leaves; k++)
				shed(self, at, dir, around + HALF_PI + (fix)((int64_t)TWO_PI * k / std::max(1, leaves)), gene(Gene::Spread));
	}
	// its tip: a crowning cluster (every tip ends in leaves, the leader's too: a crown never ends in a bare spike),
	// and on the last level's a flower
	{
		const bool last = level == levels || levels == 0;
		const int32_t crown = last ? count(Gene::Terminal) : std::max(count(Gene::Terminal) / 2, leaves);
		for (int32_t k = 0; k < crown && t.leafing > 0; k++) {
			// the youngest stand up in the heart, the oldest lean out furthest
			const fix outer = ratio(2 * k + 1, 2 * crown);
			shed(self, at, dir, (fix)(((int64_t)GOLDEN * k) % TWO_PI), mul(gene(Gene::Spread), lerp(R(35), R(120), outer)));
		}
		if (last && t.flowering > 0 && gene(Gene::Bloom) > 0 && rng.unit() < gene(Gene::Bloom))
			m_graph.buds.push_back({ at, self });
		// (in leaf, it bears: the rng drawn only for a plant that fruits, so the rest grow as they did; one that bears
		// along its twigs or on its old wood still draws it, so its crown's the same wherever it bears: borne())
		if (last && t.leafing > 0 && gene(Gene::Fruit) > 0 && rng.unit() < gene(Gene::Fruit) && m_graph.fruit.bear == 0)
			m_graph.fruits.push_back({ at, self });
	}
}

/*
	Its roots: off its first stem, each out and down to the ground, evenly round it. Left low on the stem and reaching
	little they're buttresses, falling steep from it and running along the ground; left high and reaching far, stilts,
	arching out from it and down. Each a curve from where it leaves through a bend (out at its height for a stilt,
	down by the stem for a buttress) to the ground, thinning to ROOT_TIP. Grown last and by draws of their own, so its
	crown is the same with roots or without.
*/
void Grower::roots(fix height)
{
	const int32_t n = count(Gene::Roots);
	if (n <= 0 || m_graph.axes.empty() || m_graph.axes[0].points.empty())
		return;
	Rng own{ seed ^ 0x524f4f54u }; // "ROOT"
	int32_t joint = 0;
	Graph::Point base; // (a copy: the roots pushed onto the axes move the stem's points)
	{
		const std::vector<Graph::Point> &stem = m_graph.axes[0].points;
		const fix rise = m_graph.axes[0].from.y + mul(gene(Gene::RootRise), height);
		while (joint + 1 < (int32_t)stem.size() && stem[joint].at.y < rise)
			joint++;
		base = stem[joint];
	}
	const V from = base.at;
	const fix thick = maxx(mul(base.radius, gene(Gene::RootGirth)), R(30));
	const fix turn = own.in(0, TWO_PI), share = TWO_PI / n;
	for (int32_t k = 0; k < n; k++) {
		fix s, c;
		sincos(turn + share * k + mul(share, mul(ROOT_WOBBLE, own.in(-ONE, ONE))), s, c);
		// (out from the stem's side, at least a voxel, and no further than a plant may reach)
		const fix far = base.radius + maxx(mul(mul(gene(Gene::RootReach), height), own.in(R(80), R(120))), ONE);
		const fix room = (fix)std::min<int64_t>(m_reach_most - length({ from.x, 0, from.z }), INT32_MAX);
		const fix reach = std::min(far, room);
		if (reach <= 0)
			continue;
		// (to the ground where it reaches: down over a bank, a step or a cliff's edge, it arches out and falls to it)
		const V to{ from.x + mul(c, reach), 0, from.z + mul(s, reach) };
		const V end{ to.x, groundAt(to.x, to.z), to.z };
		const fix drop = from.y - end.y;
		const fix arch = clamp(div(drop, reach), 0, ONE);
		const fix out = mul(reach, lerp(R(10), R(80), arch));
		const V bend{ from.x + mul(c, out), end.y + mul(maxx(drop, 0), arch), from.z + mul(s, out) };
		const int32_t steps = std::max(2, roundInt(length(bend - from) + length(to - bend)));
		Graph::Axis root{ 0, joint, -1, from, {} };
		for (int32_t i = 1; i <= steps; i++) {
			const fix u = ratio(i, steps), v = ONE - u;
			const V at = scaled(from, mul(v, v)) + scaled(bend, 2 * mul(u, v)) + scaled(end, mul(u, u));
			root.points.push_back({ at, mul(thick, lerp(ONE, ROOT_TIP, u)) });
		}
		m_graph.axes.push_back(std::move(root));
	}
}

void Grower::shed(int32_t on, V at, V axis, fix around, fix spread)
{
	if ((int32_t)m_graph.leaves.size() >= MOST_LEAVES)
		return;
	const fix size = mul(gene(Gene::Size) * t.grain, rng.in(R(85), R(115)));
	m_graph.leaves.push_back({ at, turned(axis, around, spread), mul(size, lerp(R(40), ONE, t.leafing)), on,
		(int32_t)m_graph.axes[on].points.size() - 1 });
}

// `d` turned `angle` off itself toward the side at `around` (radians round it).
V turned(V d, fix around, fix angle)
{
	// (two directions square to `d` and to each other)
	const V other = fabsx(d.y) < R(90) ? V{ 0, ONE, 0 } : V{ ONE, 0, 0 };
	const V e1 = unit(cross(other, d), { ONE, 0, 0 });
	const V e2 = cross(d, e1);
	fix s, c, as, ac;
	sincos(around, s, c);
	sincos(angle, as, ac);
	const V side = scaled(e1, c) + scaled(e2, s);
	return unit(scaled(d, ac) + scaled(side, as));
}

leaf::Form formOf(const Traits &t)
{
	const auto count = [&](Gene g) { return roundInt(t.gene(g)); };
	return {
		t.gene(Gene::Stalk), t.gene(Gene::Width), t.gene(Gene::Widest), t.gene(Gene::Point),
		t.gene(Gene::Heart), t.gene(Gene::Teeth), t.gene(Gene::Lobes), t.gene(Gene::Cut), t.gene(Gene::Splits), t.gene(Gene::Holes),
		count(Gene::Compound), count(Gene::Leaflets),
		t.gene(Gene::Droop), t.gene(Gene::Curl), t.gene(Gene::Variegate),
		count(Gene::Thick),
	};
}

/*
	Fruit along its twigs (Bear 1: a currant's, a gooseberry's) or on its old wood (2: a fig's, a cacao's, a redbud's),
	where its tips don't bear. At every few points of each twig, or of each stem and bough out of its foot and short of
	its crown, a chance by how freely it bears; on old wood out on the bark. By draws of its own, so its crown is the
	same wherever it bears, as roots().
*/
void Grower::borne()
{
	const int32_t bear = m_graph.fruit.bear;
	if (bear == 0 || t.leafing <= 0 || gene(Gene::Fruit) <= 0)
		return;
	Rng own{ seed ^ 0x46525554u }; // "FRUT"
	int32_t last = 0;
	for (const Graph::Axis &a : m_graph.axes)
		last = std::max(last, a.level);
	const fix chance = mul(gene(Gene::Fruit), bear == 1 ? ALONG_BEARS : OLD_BEARS_CHANCE);
	for (int32_t i = 0; i < (int32_t)m_graph.axes.size(); i++) {
		const Graph::Axis &a = m_graph.axes[(size_t)i];
		const bool twig = a.level == last, old = a.level >= 0 && a.level < std::max(1, last);
		if (bear == 1 ? !twig : !old)
			continue;
		const int32_t n = (int32_t)a.points.size();
		for (int32_t j = BEAR_EVERY / 2; j < n && (int32_t)m_graph.fruits.size() < MOST_BORNE; j += BEAR_EVERY) {
			const fix along = ratio(j, n);
			if (bear == 1 ? along < TWIG_BEARS_FROM : along < OLD_BEARS[0] || along > OLD_BEARS[1])
				continue;
			if (own.unit() >= chance)
				continue;
			V at = a.points[(size_t)j].at;
			if (bear == 2) {
				const fix turn = own.in(0, TWO_PI), r = a.points[(size_t)j].radius;
				at = at + V{ mul(r, terragen::cos(turn)), 0, mul(r, terragen::sin(turn)) };
			}
			m_graph.fruits.push_back({ at, i, j });
		}
	}
}

} // namespace

} // namespace flora
