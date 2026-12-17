// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/terragen/src/land/relief/amplify.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/lattice.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/stages.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/grid/grid.h"
#include <algorithm>
#include <atomic>
#include <stdexcept>

namespace terragen {

namespace {

// Each octave's depth: relief · k_s · cell, × fall for each octave finer
// (2^−0.35: the big valleys organise the small, as drainage does), never
// steeper than critical (a hillside's gradient: past it, it slides)
// (relief, fall and critical: the tuning's gullies)
// Below a hillside's length (metres) nothing's gullied; and never under SMALLEST blocks
// (hillside_m: the tuning's gullies)
const int64_t SMALLEST = 4;
// The smooth surface: a Wendland kernel over the cells within REACH spacings
const fix REACH = ratio(12, 10);
// A lattice point's reach, in its lattice's spacings
const fix SPREAD = ratio(3, 2);
// The fractional bits of a place in blocks, here
const int SUB = 8;

struct V
{
	int64_t x, y, z; // fixed, or blocks at SUB bits (as the use says)
};

int64_t dot(const V &a, const V &b) { return (a.x * b.x + a.y * b.y + a.z * b.z) >> FRAC; }
V cross(const V &a, const V &b)
{
	return { (a.y * b.z - a.z * b.y) >> FRAC, (a.z * b.x - a.x * b.z) >> FRAC, (a.x * b.y - a.y * b.x) >> FRAC };
}
V scaled(const V &a, int64_t k) { return { (a.x * k) >> FRAC, (a.y * k) >> FRAC, (a.z * k) >> FRAC }; }
int64_t length(const V &a) { return (int64_t)isqrt((uint64_t)(a.x * a.x + a.y * a.y + a.z * a.z)); }
V unit(const V &a)
{
	const int64_t l = length(a);
	return l == 0 ? V{ 0, 0, 0 } : V{ (a.x << FRAC) / l, (a.y << FRAC) / l, (a.z << FRAC) / l };
}

int64_t floorDiv(int64_t a, int64_t b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

uint64_t mix(uint64_t v)
{
	v ^= v >> 30;
	v *= 0xbf58476d1ce4e5b9ull;
	v ^= v >> 27;
	v *= 0x94d049bb133111ebull;
	v ^= v >> 31;
	return v;
}

// Each Amplifier's own mark on the nodes threads keep of it (never 0)
uint64_t nextOwner()
{
	static std::atomic<uint64_t> next{ 1 };
	return next++;
}

// a wave's sine and cosine at `turns` (fixed, any: only its fraction counts),
// off a table made once by the same integer CORDIC, straight between its
// entries (the gullies' waves: CORDIC each was a sixth of a column's time)
constexpr int WAVE_BITS = 10;
struct Wave
{
	fix sin, cos;
};
Wave wave(fix turns);

// The cells a place's three reach for the smooth surface (them, and two rings round each), found once for the
// three and kept by the thread: the columns of a tile share their three for dozens at a time, and finding them
// (with the duplicates passed) was most of smooth()'s cost (sprint 148)
constexpr int REACHED = 96;
struct Reached
{
	std::array<int32_t, 3> cells{ -1, -1, -1 };
	int count = 0;
	std::array<int32_t, REACHED> near;
	std::array<Place, REACHED> at; // their centres
};
const Reached &reached(const Sphere &sphere, const std::array<int32_t, 3> &cells);

} // namespace

Amplifier::Amplifier(const Opts &o) :
	m_grid(o.grid), m_radius(o.radius), m_cell_blocks(o.cell_blocks), m_height(o.height), m_seed(o.seed), m_tuning(o.tuning),
	m_owner(nextOwner()),
	m_nodes(lattice::nodesFor(o.radius, FIELD_STEP)),
	m_step_wide(std::min<int64_t>(FIELD_STEP_WIDE, (o.cell_blocks >> FRAC) / 4)),
	m_nodes_wide(m_step_wide > FIELD_STEP ? lattice::nodesFor(o.radius, m_step_wide) : 0)
{
	const Grid &grid = o.grid;
	const Sphere &sphere = gridSphere();
	// each cell's channel steepness: its fall to its receiver over the way
	// (blocks a block), × √ the rain it drains (in cells)
	m_ks.assign(grid.size(), 0);
	for (int32_t c = 0; c < grid.size(); c++) {
		const int32_t r = grid.receiver[c];
		if (r < 0 || grid.eroded[c] < 0)
			continue;
		const int64_t fall = (int64_t)std::max<fix>(0, grid.filled[c] - std::max<fix>(0, grid.filled[r])) * m_height >> FRAC; // blocks, fixed
		int64_t gap = 0;
		const fix *d = sphere.distancesBegin(c);
		for (const int32_t *p = sphere.neighboursBegin(c); p != sphere.neighboursEnd(c); p++, d++)
			if (*p == r)
				gap = (int64_t)*d * m_radius; // blocks, fixed
		if (gap <= 0)
			continue;
		const int64_t slope = (fall << FRAC) / gap;
		m_ks[c] = (fix)std::min<int64_t>(INT32_MAX, mulShift(slope, sqrtWide64(std::max<int64_t>(ONE, grid.drained[c])), FRAC));
	}
	// the octaves: half a cell, halving, down to a hillside's length
	const int64_t least = std::max<int64_t>(SMALLEST, ((int64_t)m_tuning.hillside_m * o.metre) >> FRAC);
	for (int64_t l = (o.cell_blocks >> FRAC) / 2; l >= least; l /= 2)
		m_octaves.push_back(l);
}

fix Amplifier::smooth(const std::vector<fix> &field, const Place &p) const
{
	return smooth(field, field, p)[0];
}

std::array<fix, 2> Amplifier::smooth(const std::vector<fix> &a, const std::vector<fix> &b, const Place &p) const
{
	const stages::Timer timer(stages::Stage::Smooth);
	const Sphere &sphere = gridSphere();
	const int64_t reach = (int64_t)mul(REACH, sphere.spacing()) << (PLACE_FRAC - FRAC);
	// (a cell within REACH of the place is within that of one of its three)
	const Reached &near = reached(sphere, sphere.spot(p.dir()).cells);
	// (out of reach by squares, as ⌊√n⌋ ≥ reach exactly when n ≥ reach²: the root only for the few in it)
	const uint64_t reach2 = (uint64_t)reach * (uint64_t)reach;
	int64_t sum_a = 0, sum_b = 0, weights = 0;
	for (int k = 0; k < near.count; k++) {
		const Place &c = near.at[(size_t)k];
		const int64_t x = (int64_t)p.x - c.x, y = (int64_t)p.y - c.y, z = (int64_t)p.z - c.z;
		const uint64_t n = (uint64_t)(x * x) + (uint64_t)(y * y) + (uint64_t)(z * z);
		if (n >= reach2)
			continue;
		const int64_t d = (int64_t)isqrt(n); // (chord(), as it reads)
		const fix q = (fix)((d << FRAC) / reach), o = ONE - q;
		const fix w = mul(mul(mul(o, o), mul(o, o)), 4 * q + ONE); // (1 − q)⁴ (4q + 1)
		sum_a += (int64_t)w * a[(size_t)near.near[(size_t)k]];
		sum_b += (int64_t)w * b[(size_t)near.near[(size_t)k]];
		weights += w;
	}
	if (weights <= 0)
		throw std::logic_error("terragen::Amplifier::smooth: no cell within reach");
	return { (fix)(sum_a / weights), (fix)(sum_b / weights) };
}

int64_t Amplifier::relief(const Place &p, const Field &f, int64_t below) const
{
	const stages::Timer timer(stages::Stage::Smooth);
	if (m_octaves.empty())
		return 0;
	// the place's up, and the smooth surface's slope there (blocks a block)
	const Dir up = p.dir();
	const V n{ up.x, up.y, up.z };
	V slope{ f.slope[0], f.slope[1], f.slope[2] };
	const int64_t ks = f.ks;

	// the place in blocks, at SUB fractional bits
	const V at_blocks{ (int64_t)p.x * m_radius >> (PLACE_FRAC - SUB), (int64_t)p.y * m_radius >> (PLACE_FRAC - SUB),
		(int64_t)p.z * m_radius >> (PLACE_FRAC - SUB) };
	int64_t height = 0, fall = ONE;
	for (size_t k = 0; k < m_octaves.size(); k++, fall = mulShift(fall, m_tuning.fall, FRAC)) {
		const int64_t steep = length(slope);
		if (steep < 4 || (below > 0 && m_octaves[k] >= below))
			continue; // (no way down to groove; or the streams' own)
		const V across = cross(n, unit(slope));
		const int64_t L = m_octaves[k], spacing = L << SUB, reach = (int64_t)mul(SPREAD, (fix)L) << SUB, reach2 = reach * reach;
		const int64_t cx = floorDiv(at_blocks.x, spacing), cy = floorDiv(at_blocks.y, spacing), cz = floorDiv(at_blocks.z, spacing);
		int64_t c = 0, s = 0;
		for (int64_t i = -1; i <= 1; i++)
			for (int64_t j = -1; j <= 1; j++)
				for (int64_t l = -1; l <= 1; l++) {
					// the lattice point, jittered within its cube
					const uint64_t h = mix(((uint64_t)(cx + i) * 0x9e3779b97f4a7c15ull) ^ ((uint64_t)(cy + j) * 0xc2b2ae3d27d4eb4full) ^
							((uint64_t)(cz + l) * 0x165667b19e3779f9ull) ^ ((uint64_t)m_seed << 32 | (uint64_t)k));
					const V o{ at_blocks.x - ((cx + i) * spacing + (int64_t)((h & 0xfffff) * (uint64_t)spacing >> 20)),
						at_blocks.y - ((cy + j) * spacing + (int64_t)((h >> 20 & 0xfffff) * (uint64_t)spacing >> 20)),
						at_blocks.z - ((cz + l) * spacing + (int64_t)((h >> 40 & 0xfffff) * (uint64_t)spacing >> 20)) };
					// (by squares, no root: (1 − r²/R²)², as smooth to nothing at its reach)
					const int64_t r2 = o.x * o.x + o.y * o.y + o.z * o.z;
					if (r2 >= reach2)
						continue;
					const fix q = ONE - (fix)((r2 << FRAC) / reach2), w = mul(q, q); // (r2 < 2^40: no overflow)
					// its wave across the slope: in turns of the lattice's spacing
					const fix turns = (fix)(((o.x * across.x + o.y * across.y + o.z * across.z) / spacing) % ONE);
					const Wave wv = wave(turns);
					c += mul(w, wv.cos);
					s += mul(w, wv.sin);
				}
		const int64_t m = (int64_t)isqrt((uint64_t)(c * c + s * s));
		if (m < 16)
			continue;
		const int64_t cn = (c << FRAC) / m, sn = (s << FRAC) / m;
		// how deep: the drainage's fall at this size, held to a hillside's
		const int64_t a = std::min(mulShift(mulShift(mulShift(m_tuning.relief, ks, FRAC), m_cell_blocks, FRAC), fall, FRAC),
				(int64_t)m_tuning.critical * L * ONE / TWO_PI);
		height += (a * cn) >> FRAC;
		// the slope it leaves the next octave: its grooves across this one
		const int64_t groove = -(((a * sn) >> FRAC) * TWO_PI >> FRAC) / L;
		slope = { slope.x + (across.x * groove >> FRAC), slope.y + (across.y * groove >> FRAC), slope.z + (across.z * groove >> FRAC) };
	}
	return height;
}

namespace {

Wave wave(fix turns)
{
	static const std::array<fix, (1 << WAVE_BITS) + 1> table = [] {
		std::array<fix, (1 << WAVE_BITS) + 1> t{};
		for (int k = 0; k <= 1 << WAVE_BITS; k++) {
			fix s, c;
			sincos(mul(ratio(k, 1 << WAVE_BITS), TWO_PI), s, c);
			t[(size_t)k] = s;
		}
		return t;
	}();
	const auto at = [&](uint32_t t) {
		t &= ONE - 1;
		const uint32_t k = t >> (FRAC - WAVE_BITS), part = t & ((1u << (FRAC - WAVE_BITS)) - 1);
		return table[k] + (fix)(((int64_t)(table[k + 1] - table[k]) * part) >> (FRAC - WAVE_BITS));
	};
	return { at((uint32_t)turns), at((uint32_t)turns + ONE / 4) };
}

const Reached &reached(const Sphere &sphere, const std::array<int32_t, 3> &cells)
{
	// (a few: a tile's columns cross between neighbouring threes, and the slope's reads stray into the next)
	constexpr int KEPT = 8;
	thread_local std::array<Reached, KEPT> kept;
	thread_local const Sphere *of = nullptr;
	thread_local int next = 0;
	if (of != &sphere) {
		kept = {};
		of = &sphere;
	}
	for (const Reached &r : kept)
		if (r.cells == cells)
			return r;
	Reached &r = kept[(size_t)next];
	next = (next + 1) % KEPT;
	r.cells = cells;
	r.count = 0;
	// in the order found, the first REACHED kept, as ever
	const auto add = [&](int32_t c) {
		for (int k = 0; k < r.count; k++)
			if (r.near[(size_t)k] == c)
				return;
		if (r.count < REACHED) {
			r.near[(size_t)r.count] = c;
			r.at[(size_t)r.count] = Place(sphere.centre(c));
			r.count++;
		}
	};
	for (int32_t c : cells) {
		add(c);
		for (const int32_t *q = sphere.neighboursBegin(c); q != sphere.neighboursEnd(c); q++) {
			add(*q);
			for (const int32_t *n = sphere.neighboursBegin(*q); n != sphere.neighboursEnd(*q); n++)
				add(*n);
		}
	}
	return r;
}

} // namespace

} // namespace terragen
