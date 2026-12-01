// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/life/flora/grow/grow.h"
#include "library/life/flora/common/maths.h"
#include "library/life/flora/derive/voxels.h"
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
const int32_t MOST_AXES = 2500, MOST_LEAVES = 9000;

V turned(V d, fix around, fix angle);
leaf::Form formOf(const Traits &t);

class Grower
{
public:
	Grower(const Traits &t, uint32_t seed) : t(t), rng{ seed } {}

	Graph grow();

private:
	const Traits &t;
	Rng rng;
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
	void axis(int32_t parent, int32_t joint, int32_t level, V at, V dir, fix length, fix radius);
	void shed(int32_t on, V at, V axis, fix around, fix spread);
};

} // namespace

Graph graph(const Traits &traits, uint32_t seed)
{
	return Grower(traits, seed).grow();
}

namespace {

Graph Grower::grow()
{
	m_graph.grain = t.grain;
	m_graph.woody = gene(Gene::Woody) >= HALF;
	m_graph.leaf = formOf(t);
	m_graph.flower = { gene(Gene::Raised) * t.grain, gene(Gene::Head) * t.grain };
	m_graph.fruit = { gene(Gene::Berry) * t.grain, gene(Gene::Hang) };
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
		m_pending.push_back({ -1, -1, 0, { mul(out, c), 0, mul(out, s) }, dir, length, maxx(mul(gene(Gene::Girth), height), R(30)) });
	}
	while (!m_pending.empty()) {
		const Pending p = m_pending.front();
		m_pending.pop_front();
		axis(p.parent, p.joint, p.level, p.at, p.dir, p.length, p.radius);
	}
	return std::move(m_graph);
}

// How long a branch is, by where it leaves its parent: the crown gene says where branches are longest.
fix Grower::crowned(fix along) const
{
	const fix peak = (gene(Gene::Crown) + ONE) / 2;
	return maxx(SHORTEST, ONE - mul(R(130), fabsx(along - peak)));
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
		if (at.y < 0)
			at.y = 0;
		if (((int64_t)at.x * at.x + (int64_t)at.z * at.z) >> 16 > m_reach_most * m_reach_most >> 16)
			break; // (as far as it may reach: its tip's here)
		const fix here = mul(radius, ONE - mul(gene(Gene::Taper), along));
		m_graph.axes[self].points.push_back({ at, here });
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
		// (in leaf, it bears: the rng drawn only for a plant that fruits, so the rest grow as they did)
		if (last && t.leafing > 0 && gene(Gene::Fruit) > 0 && rng.unit() < gene(Gene::Fruit))
			m_graph.fruits.push_back({ at, self });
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

} // namespace

} // namespace flora
