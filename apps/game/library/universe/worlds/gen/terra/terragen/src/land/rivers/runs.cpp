// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/terragen/src/land/detail.h"
#include "library/universe/worlds/gen/terra/terragen/src/world.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/shape/drainage.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/surface/lid.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/climate/climate.h"
#include "library/universe/space/system/planet.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/grid/plates.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/noise.h"
#include "library/universe/space/system/sun.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/parallel.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/progress.h"
#include "library/universe/worlds/gen/terra/terragen/src/land/rivers/water_top.h"
#include <algorithm>
#include <cmath>
#include <future>
#include <mutex>
#include <stdexcept>

namespace terragen {



// Rivers' width (sprint 110, by water since 116): as real rivers', RIVER_WIDTH
// × √ of the area they drain (m²) at Earth's rain: a metre for a square
// kilometre, 40 m for a thousand, two kilometres for the Amazon's (hydraulic
// geometry: width as √ of discharge). `water` is what runs off (Grid::
// discharge) over its area, in blocks², so a dry basin's river is thin. A
// planet R / R⊕ of Earth's is that much smaller across, so in blocks a river
// is river::WIDTH √water whatever its size, made river::BOLD times wider to be
// seen and sailed (never more than the land's own heights are made taller,
// √(R⊕ / R): a planet Earth's size has rivers as they are). Before, as wide
// as the heights: 8× on the default planet, and a river draining a few
// hundred km² was 170 m across.
int64_t World::riverWidth(int64_t water) const
{
	const int64_t blocks = mulShift((int64_t)isqrt((uint64_t)std::max<int64_t>(0, water)) * river::WIDTH, river::bold(m_metre), FRAC);
	return std::max<int64_t>(toFix(1), blocks);
}

bool World::drawn(int32_t c) const
{
	const Grid &g = *m_grid;
	return g.base[c] >= 0 && g.river_threshold != INT64_MAX && g.runoff[c] * CREEK_SHARE >= g.river_threshold;
}

void World::shapeRuns()
{
	const Grid &g = *m_grid;
	const Sphere &sphere = gridSphere();
	constexpr int NEAR = 8; // fractional bits of a position (ground()'s)
	m_runs.assign((size_t)g.size(), RunShape{});
	// each cell's river's outlet: a river system's character is its own, all
	// along it (one winds lazily, its neighbour on the same plain straighter)
	std::vector<int32_t> outlet((size_t)g.size());
	for (int32_t c : upstreamOrder(g.receiver))
		outlet[(size_t)c] = g.receiver[c] < 0 ? c : outlet[(size_t)g.receiver[c]];
	for (int32_t i = 0; i < g.size(); i++) {
		const int32_t r = g.receiver[i];
		if (r < 0 || !drawn(i))
			continue;
		RunShape &shape = m_runs[i];
		// A river's full width grows as √ of the flow (3 + 2√flow blocks on
		// the default planet); a larger planet's rivers drain more (its cells
		// are larger), so with the planet's size (in 64 bits; never wider
		// than a sixth of a cell, the land it drains between).
		// A creek (below a river's flow) is one to five blocks across, on any
		// planet: what drains a hillside, not a cell. A river grows from
		// there to its full width over its first few times the threshold,
		// so the channel doesn't jump where one becomes the other.
		// As wide as what it drains (riverWidth: the streams below the grid
		// by the same rule, so a stream grows on into its river), never wider
		// than a sixth of a cell, the land it drains between
		const int64_t cell = m_cell_blocks >> FRAC;
		const int64_t water = mulShift(g.discharge[i], cell * cell, FRAC);
		const int64_t width = std::min(riverWidth(water), m_cell_blocks / WIDEST);
		shape.width = width;
		// positions from the cell's centre, blocks to 1/256
		const Place from(sphere.centre(i));
		const auto offset = [&](int32_t c) {
			const Place p(sphere.centre(c));
			return std::array<int64_t, 3>{ blocksFine((int64_t)p.x - from.x) >> (FRAC - NEAR), blocksFine((int64_t)p.y - from.y) >> (FRAC - NEAR),
				blocksFine((int64_t)p.z - from.z) >> (FRAC - NEAR) };
		};
		const std::array<int64_t, 3> b = offset(r);
		const int64_t sx = b[0], sy = b[1], sz = b[2];
		const int64_t len2 = (sx * sx + sy * sy + sz * sz) >> NEAR;
		if (len2 == 0)
			continue;
		const int64_t len = std::max<int64_t>(1, (int64_t)isqrt((uint64_t)(len2 << NEAR))); // 1/256 blocks
		// How sharply it turns: a river on the flat wanders (a floodplain's
		// loops), one falling steeply barely does; by the run's fall over its
		// length, from MEANDER_FLAT to MEANDER_STEEP
		const int64_t fall = std::max<int64_t>(0, (int64_t)waterBlocks(g.filled[i]) - (g.base[r] < 0 ? 0 : waterBlocks(g.filled[r]))) << FRAC;
		shape.run = std::max<int64_t>(ONE, len << (FRAC - NEAR));
		const fix grade = (fix)std::min<int64_t>(ONE, (fall << FRAC) / shape.run);
		// and by its rock: soft banks give way and the loops grow, hard ones
		// hold the river to its line (MEANDER_HARD to MEANDER_SOFT of it)
		const fix banks = MEANDER_SOFT + mul(MEANDER_HARD - MEANDER_SOFT, hardness(from.dir()));
		fix wander_by = mul(ONE - smooth(clamp(div(grade - MEANDER_FLAT, MEANDER_STEEP - MEANDER_FLAT), 0, ONE)), banks);
		// Its kind (river_kind.h): braided where it's steep for what it
		// carries (braids(), sprint 112), cut into the rock, confined in its
		// valley or meandering on its own sediment; each its width, wander,
		// bars and banks
		// How the hills hold it: its valley's depth (the streams' valley at the
		// cell's scale, VALLEY_DEPTH · k_s · cell) against its width. A river
		// far smaller than its valley is held to it, and bends round its spurs;
		// one as wide as its valley's deep is on a plain of its own making
		const int64_t valley = mulShift(mulShift(VALLEY_DEPTH, std::max<fix>(0, m_amplifier->steepnesses()[(size_t)i]), FRAC), m_cell_blocks, FRAC);
		const int64_t deep = (valley << FRAC) / std::max<int64_t>(width, ONE); // fixed
		shape.confined = smooth(clamp(div((fix)std::clamp<int64_t>(deep - CONFINED_FROM, -ONE, toFix(1000)), CONFINED_TO - CONFINED_FROM), 0, ONE));
		const bool braid = braids(water, grade, m_radius, m_metre, glacial(i, (int64_t)waterBlocks(g.filled[i]) << FRAC));
		shape.kind = river::kindOf(braid, alluvium(g.sediment[i]), hardness(from.dir()), grade, shape.confined);
		shape.braided = shape.kind == river::Kind::Braided;
		const river::Look &look = river::look(shape.kind);
		shape.width = std::min<int64_t>(mulShift(width, look.width, FRAC), m_cell_blocks / WIDEST);
		// its meanders' sharpest turn: its kind's, as far as its grade and banks let it
		uint32_t own = (uint32_t)outlet[(size_t)i] * 0x9e3779b1u ^ m_code.seed_hash ^ 0x5bd1e995u;
		own ^= own >> 15;
		own *= 0x85ebca77u;
		own ^= own >> 13;
		// and its reaches': winding more here, straighter there, by a slow
		// noise along the land (a few cells a swing)
		const fix reach = clamp(HALF + fbm(from, m_code.seed_hash + RIVER_REACHES, m_meander / 3, 2, HALF) * 2, 0, ONE);
		const fix character = mul(RIVER_CHARACTER_LEAST + (fix)(own % (uint32_t)(RIVER_CHARACTER_SPREAD + 1)), REACH_LEAST + mul(REACH_MOST - REACH_LEAST, reach));
		// (a small river turns less: loops are built on a floodplain, by a
		// river with the water to build one; under SMALL wide it wanders)
		const fix size = clamp(div((fix)std::min<int64_t>(width, toFix(1000)), toFix(SMALL)), ratio(35, 100), ONE);
		const fix free = mul(mul(mul(look.turn, std::min<fix>(ONE, wander_by)), character), size);
		// held by the hills, it turns as its valley does, round the spurs
		// from either side, SPUR_TURN at most, a bend each SPUR of a cell
		const fix angle = free + mul(std::min<fix>(SPUR_TURN, free + SPUR_TURN / 2) - free, shape.confined);
		const int64_t loop = riverLoop(width) + mulShift(mulShift(m_cell_blocks, SPUR, FRAC) - riverLoop(width), shape.confined, FRAC);
		uint32_t hash = ((uint32_t)i * 0x9e3779b1u) ^ m_code.seed_hash;
		hash ^= hash >> 15;
		hash *= 0x85ebca77u;
		hash ^= hash >> 13;
		// (most loops lean downstream, as the water's push carries them; some up)
		const fix skew = (fix)(ratio(6, 100) + (fix)(hash % (uint32_t)ratio(9, 100))) * ((hash >> 24) % 5 == 0 ? -1 : 1);
		// The run bowed so it leaves and arrives along the way the river
		// runs through each end (halfway between the run before and this,
		// this and the next): runs share their direction where they meet,
		// and a river turns there in a curve, not a corner (a cubic
		// across the run, Hermite's, its end slopes those ways)
		const int64_t ux = from.x >> 16, uy = from.y >> 16, uz = from.z >> 16;
		const int64_t nx = (sy * uz - sz * uy) >> 14, ny = (sz * ux - sx * uz) >> 14, nz = (sx * uy - sy * ux) >> 14;
		const int64_t nl = std::max<int64_t>(1, (int64_t)isqrt((uint64_t)(((nx * nx + ny * ny + nz * nz) >> NEAR))) << (NEAR / 2));
		const auto slopeAt = [&](int32_t a, int32_t c) -> fix {
			if (a < 0 || c < 0)
				return 0;
			const std::array<int64_t, 3> f = offset(a), e = offset(c);
			const int64_t wx = e[0] - f[0], wy = e[1] - f[1], wz = e[2] - f[2];
			const int64_t wl = (int64_t)isqrt((uint64_t)((wx * wx + wy * wy + wz * wz) >> NEAR)) << (NEAR / 2);
			if (wl == 0)
				return 0;
			// the way through the end: this run's way and the other's, each a unit (fixed)
			const int64_t cl = (int64_t)isqrt((uint64_t)len2) << (NEAR / 2);
			const int64_t tx = (sx << FRAC) / cl + (wx << FRAC) / wl, ty = (sy << FRAC) / cl + (wy << FRAC) / wl, tz = (sz << FRAC) / cl + (wz << FRAC) / wl;
			const int64_t on = (tx * sx + ty * sy + tz * sz) / cl, off = (tx * nx + ty * ny + tz * nz) / nl;
			return on <= 0 ? 0 : (fix)std::clamp<int64_t>((off << FRAC) / on, -ONE, ONE);
		};
		shape.line = RiverLine({ shape.run, loop, angle, skew, slopeAt(m_upstream[i], i),
				slopeAt(r, g.base[r] < 0 ? -1 : g.receiver[r]), hash });
	}
}

Place World::unwarped(const Place &p) const
{
	// the column ground() warps onto p: at with at + warp(at) = p. Read once
	// at p the warp was off by its own change across it, up to 80 blocks on a
	// river's line, so valleys and streams missed the water; each read at the
	// last guess closes it (a third of a cell's waves two cells long: a few
	// steps to under a block)
	Place at = p;
	for (int step = 0; step < UNWARP_STEPS; step++) {
		const std::array<fix, 3> by = m_warp.at(at);
		int64_t w[3];
		for (int k = 0; k < 3; k++)
			w[k] = (int64_t)by[(size_t)k] * gridSphere().spacing() >> (2 * FRAC - PLACE_FRAC);
		at = placeOf((int64_t)p.x - w[0], (int64_t)p.y - w[1], (int64_t)p.z - w[2]);
	}
	return at;
}

void World::profileRuns()
{
	const Grid &g = *m_grid;
	const int32_t n = g.size();
	constexpr int P = PROFILE;
	m_profile.assign((size_t)n * (P + 1), 0);
	m_profiled = std::make_unique<std::once_flag[]>(n);
	// Each drawn run's level is a block under the network's own bed at its
	// start (linkHeight: the grid's heights, which the land is carved to: the
	// river cuts its way, ground()), never the finished land read there: that
	// was a full read of the ground at every run, most of making a world, and
	// matched the bed within a block or two at nine runs in ten (sprint 110)
	Step step(m_code.text, "river levels", n);
	std::vector<int32_t> bed(n, INT32_MAX);
	for (int32_t c = 0; c < n; c++)
		if (m_runs[c].run != 0 && drawn(c))
			bed[c] = (int32_t)(linkHeight(c, 0) >> FRAC);
	step.advance(n);
	// each node's level: a block under its bed, no higher than any drawn
	// run into it (upstream first: more drains through a cell than into it
	// from any one donor); a lake's is its water, the sea's 0
	const auto fixed = [&](int32_t c) -> std::optional<int32_t> {
		if (g.base[c] < 0)
			return 0;
		if (g.lake[c])
			return waterBlocks(g.filled[c]) - 1;
		return std::nullopt;
	};
	std::vector<int32_t> level(n, INT32_MAX);
	std::vector<int32_t> order;
	for (int32_t c = 0; c < n; c++)
		if (m_runs[c].run != 0 && drawn(c))
			order.push_back(c);
	std::sort(order.begin(), order.end(), [&](int32_t a, int32_t b) { return g.drained[a] != g.drained[b] ? g.drained[a] < g.drained[b] : a < b; });
	for (int32_t c : order) {
		const std::optional<int32_t> f = fixed(c);
		level[c] = f ? *f : std::max(0, std::min(level[c], bed[c] - 1)); // (never under the sea's level)
		const int32_t r = g.receiver[c];
		if (!fixed(r))
			level[r] = std::min(level[r], level[c]);
	}
	// and none lower than what it runs into: a lake or the sea standing higher
	// backs the water up the river to its level (downstream first)
	for (auto it = order.rbegin(); it != order.rend(); ++it) {
		const int32_t c = *it, r = g.receiver[c];
		const std::optional<int32_t> fr = fixed(r);
		level[c] = std::max(level[c], fr ? *fr : level[r]);
	}
	// each run's ends; the points between, profileRun
	for (int32_t c : order) {
		const int32_t r = g.receiver[c];
		const std::optional<int32_t> fr = fixed(r);
		const int32_t end = fr ? *fr : level[r];
		int32_t *out = &m_profile[(size_t)c * (P + 1)];
		out[0] = std::max(level[c], end);
		out[P] = end;
	}
}

// Along a run, from its ends (profileRuns) and what it runs over, never the
// land read along it (a full read at each point: the coarse planet's tiles
// touch nearly every run, and read them for most of their 9 s). A river's
// profile is concave, steeper toward its head; and where a harder bed
// crosses it the drop gathers at it, while the softer beds between are worn
// gentle: over hard enough rock, a step steep enough is drawn as a fall
// (ground()), so falls stand where the rock is hard, rapids where it's less
// so, and a soft plain's river runs smooth. The land's carved to it (ground()).
void World::profileRun(int32_t c) const
{
	constexpr int P = PROFILE;
	int32_t *out = &m_profile[(size_t)c * (P + 1)];
	const int64_t drop = (int64_t)out[0] - out[P];
	if (drop <= 0) {
		for (int j = 1; j < P; j++)
			out[j] = out[P];
		return;
	}
	// each piece's share of the drop: by how far up the run it is (twice at
	// the head what it is at the foot), and as hard as its bed is, squared
	// so the hardest beds take most of it
	fix share[P];
	int64_t all = 0;
	for (int j = 0; j < P; j++) {
		const Place mid = onRun(c, ratio(2 * j + 1, 2 * P));
		const fix bed = clamp(hardness(mid.dir()) + fbm(mid, m_code.seed_hash + RIVER_BEDS, m_meander * 4, 3, HALF) - HALF, 0, ONE);
		const fix up = ONE + ratio(P - j, P);
		share[j] = mul(up, ratio(1, 8) + mul(mul(bed, bed), 4 * ONE));
		all += share[j];
	}
	int64_t fallen = 0;
	for (int j = 1; j < P; j++) {
		fallen += share[j - 1];
		out[j] = out[0] - (int32_t)(drop * fallen / all);
	}
}

const int32_t *World::profile(int32_t c) const
{
	if (m_profile.empty() || m_runs[c].run == 0 || !drawn(c))
		return nullptr;
	std::call_once(m_profiled[c], [&] { profileRun(c); });
	return &m_profile[(size_t)c * (PROFILE + 1)];
}

int64_t World::linkHeight(int32_t c, fix t) const
{
	const Grid &g = *m_grid;
	const int32_t r = g.receiver[c];
	// (the streams' valley floors, where the land's cut from them; else the
	// grid's water, a lake's cells at its bed, not its surface: the valleys
	// running into it drown, so its shore is the land's, bays up them and
	// spurs between)
	const auto height = [&](int32_t i) -> int64_t {
		if (m_streams)
			return m_streams->floor(i);
		return g.base[i] < 0 ? 0 : (int64_t)std::max<fix>(0, g.lake[i] ? std::min(g.eroded[i], g.filled[i]) : g.filled[i]) * m_height >> FRAC;
	};
	const int64_t a = height(c), b = r < 0 ? a : height(r);
	return a + mulShift(b - a, t, FRAC);
}

int64_t World::gridHeight(const Place &p) const
{
	return (int64_t)std::max<fix>(0, between(m_grid->filled, p)) * m_height >> FRAC;
}

fix World::glacial(int32_t c, int64_t height) const
{
	const fix e = (fix)std::clamp<int64_t>((height << FRAC) / std::max<int64_t>(1, m_height), 0, toFix(8));
	const fix cold = heatOfCelsius(GLACIAL_BELOW) - (m_grid->heat[c] - mul(e, LAPSE));
	return smooth(clamp(cold * 4, 0, ONE));
}

Place World::onRun(int32_t c, fix t) const
{
	const Sphere &sphere = gridSphere();
	const Place a(sphere.centre(c)), b(sphere.centre(m_grid->receiver[c]));
	const int64_t sx = (int64_t)b.x - a.x, sy = (int64_t)b.y - a.y, sz = (int64_t)b.z - a.z;
	const auto along = [&](fix u) {
		return placeOf((int64_t)a.x + mulShift(sx, u, FRAC), (int64_t)a.y + mulShift(sy, u, FRAC), (int64_t)a.z + mulShift(sz, u, FRAC));
	};
	// (a dry body's runs are never shaped: straight between the centres)
	if (m_runs.empty() || m_runs[c].run == 0)
		return along(t);
	// t along the line's own length: its point, x along the run and y across
	const RunShape &shape = m_runs[c];
	const RiverLine::At p = shape.line.at(t);
	const Place on = along((fix)std::clamp<int64_t>((p.x << FRAC) / shape.run, -ONE, 2 * ONE));
	// across the run (run × up, as ground() reads it), the offset in place units
	const int64_t ux = on.x >> 16, uy = on.y >> 16, uz = on.z >> 16;
	const Dir n = normalise(((sy >> 8) * uz - (sz >> 8) * uy), ((sz >> 8) * ux - (sx >> 8) * uz), ((sx >> 8) * uy - (sy >> 8) * ux));
	const int64_t by = (int64_t)(((__int128)p.y << PLACE_FRAC) / m_radius);
	return placeOf((int64_t)on.x + mulShift(by, n.x, FRAC), (int64_t)on.y + mulShift(by, n.y, FRAC), (int64_t)on.z + mulShift(by, n.z, FRAC));
}

void World::deltas()
{
	const Grid &g = *m_grid;
	const Sphere &sphere = gridSphere();
	m_delta_at.assign((size_t)g.size(), -1);
	std::vector<int64_t> flow_at((size_t)g.size(), 0);
	for (int32_t i = 0; i < g.size(); i++) {
		const int32_t r = g.receiver[i];
		if (!g.river(i) || g.lake[i] || r < 0 || g.base[r] >= 0 || g.lake[r] || g.base[i] > DELTA_LOW)
			continue;
		const int64_t flow = (g.drained[i] << FRAC) / g.river_threshold;
		if (flow < DELTA_FLOW || m_deltas.size() >= INT16_MAX)
			continue;
		Delta d;
		d.apex = Place(sphere.centre(i));
		d.hash = plates::mix((uint32_t)i, DELTAS, m_code.seed_hash);
		// seaward: toward the cell it runs into, in the tangent plane
		const Dir up = sphere.centre(i), to = sphere.centre(r);
		fix v[3] = { to.x - up.x, to.y - up.y, to.z - up.z };
		const fix in = mul(v[0], up.x) + mul(v[1], up.y) + mul(v[2], up.z);
		v[0] -= mul(in, up.x); v[1] -= mul(in, up.y); v[2] -= mul(in, up.z);
		const fix l = sqrt(mul(v[0], v[0]) + mul(v[1], v[1]) + mul(v[2], v[2]));
		if (l <= 0)
			continue;
		for (int k = 0; k < 3; k++)
			d.sea[k] = div(v[k], l);
		d.side[0] = mul(up.y, d.sea[2]) - mul(up.z, d.sea[1]);
		d.side[1] = mul(up.z, d.sea[0]) - mul(up.x, d.sea[2]);
		d.side[2] = mul(up.x, d.sea[1]) - mul(up.y, d.sea[0]);
		const int64_t root = sqrtWide64(flow);
		const int64_t cell = m_cell_blocks >> FRAC;
		d.width = std::min(riverWidth(mulShift(g.discharge[i], cell * cell, FRAC)), m_cell_blocks / WIDEST);
		d.radius = std::min(d.width * DELTA_WIDTHS, mulShift(m_cell_blocks, DELTA_MOST, FRAC));
		d.arms = 3 + (int)std::min<int64_t>(3, root >> FRAC >> 1);
		const int16_t k = (int16_t)m_deltas.size();
		m_deltas.push_back(d);
		// the cells it reaches (the bigger river's where two would)
		const int64_t reach = d.radius + 2 * m_cell_blocks;
		for (int32_t c : sphere.around(i, [&](int32_t c) { return blocksFine(chord(Place(sphere.centre(c)), d.apex)) <= reach; }))
			if (flow > flow_at[c]) {
				flow_at[c] = flow;
				m_delta_at[c] = k;
			}
	}
}

} // namespace terragen
