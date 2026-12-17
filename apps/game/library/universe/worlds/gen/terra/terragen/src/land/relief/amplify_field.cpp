// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The amplifier's field (sprint 141, phase 6): the grid's smooth surface,
// steepness and slope on a lattice round the sphere (base/lattice.h), each
// node exact, read between them.
#include "library/universe/worlds/gen/terra/terragen/src/land/relief/amplify.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/lattice.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/stages.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/grid/grid.h"
#include <algorithm>
#include <cstdlib>

namespace terragen {

namespace {

// This thread's nodes, of one Amplifier at a time (another's start afresh):
// direct-mapped by key
constexpr size_t KEPT = 4096;
struct Kept
{
	uint64_t owner = 0;
	struct Node
	{
		uint64_t key = UINT64_MAX;
		Amplifier::Field f;
	};
	std::array<Node, KEPT> nodes;
};
thread_local Kept kept, kept_wide; // (the fine lattice's, the wide one's: Amplifier::FIELD_STEP_WIDE)

uint64_t mixKey(uint64_t v)
{
	v ^= v >> 31;
	v *= 0x7fb5d329728ea185ull;
	v ^= v >> 27;
	return v;
}

} // namespace

Amplifier::Field Amplifier::field(const Place &p, int64_t width) const
{
	// (wider than the wide lattice, each read would make its four nodes afresh: exact, once)
	if (width > (FIELD_STEP << FRAC) && (m_nodes_wide == 0 || width > (m_step_wide << FRAC)))
		return exact(p, width > coarsest() ? Slope::Skip : Slope::Read);
	const bool wide = width > (FIELD_STEP << FRAC);
	const int64_t nodes = wide ? m_nodes_wide : m_nodes;
	const lattice::Cell cell = lattice::cellOf(p, nodes);
	Kept &k = wide ? kept_wide : kept;
	if (k.owner != m_owner) {
		k.nodes = {};
		k.owner = m_owner;
	}
	const auto node = [&](int64_t di, int64_t dj) -> const Field & {
		const uint64_t key = cell.key(di, dj);
		Kept::Node &n = k.nodes[mixKey(key) % KEPT];
		if (n.key != key) {
			n.key = key;
			n.f = exact(lattice::nodeAt(cell.face, cell.i + di, cell.j + dj, nodes));
		}
		return n.f;
	};
	// (copies: a later node may take an earlier's slot)
	const Field f00 = node(0, 0), f10 = node(1, 0), f01 = node(0, 1), f11 = node(1, 1);
	Field out;
	out.base = (fix)lattice::lerp(cell, f00.base, f10.base, f01.base, f11.base);
	out.ks = (fix)lattice::lerp(cell, f00.ks, f10.ks, f01.ks, f11.ks);
	for (size_t c = 0; c < 3; c++)
		out.slope[c] = lattice::lerp(cell, f00.slope[c], f10.slope[c], f01.slope[c], f11.slope[c]);
	return out;
}

Amplifier::Field Amplifier::exact(const Place &p, Slope slope) const
{
	Field f;
	const std::array<fix, 2> both = smooth(m_grid.eroded, m_ks, p);
	f.base = both[0];
	f.ks = both[1];
	if (slope == Slope::Skip)
		return f;
	// the slope: read a stride either way along two ways on the ground
	const Dir up = p.dir();
	const int64_t nx = up.x, ny = up.y, nz = up.z;
	// (an axis not near up; t1 = axis × up, t2 = up × t1, unit)
	int64_t ax = 0, ay = ONE, az = 0;
	if (std::abs(ny) >= ratio(9, 10)) {
		ax = ONE;
		ay = 0;
	}
	int64_t t1x = (ay * nz - az * ny) >> FRAC, t1y = (az * nx - ax * nz) >> FRAC, t1z = (ax * ny - ay * nx) >> FRAC;
	const int64_t l1 = (int64_t)isqrt((uint64_t)(t1x * t1x + t1y * t1y + t1z * t1z));
	t1x = (t1x << FRAC) / l1;
	t1y = (t1y << FRAC) / l1;
	t1z = (t1z << FRAC) / l1;
	const int64_t t2x = (ny * t1z - nz * t1y) >> FRAC, t2y = (nz * t1x - nx * t1z) >> FRAC, t2z = (nx * t1y - ny * t1x) >> FRAC;
	const int64_t stride = std::max<int64_t>(1, (m_cell_blocks >> FRAC) / 8); // blocks
	const auto at = [&](int64_t tx, int64_t ty, int64_t tz, int64_t blocks) {
		const int64_t by = (blocks << PLACE_FRAC) / m_radius; // place units
		const Place q = placeOf((int64_t)p.x + (tx * by >> FRAC), (int64_t)p.y + (ty * by >> FRAC), (int64_t)p.z + (tz * by >> FRAC));
		return (int64_t)smooth(m_grid.eroded, q) * m_height >> FRAC;
	};
	const int64_t g1 = (at(t1x, t1y, t1z, stride) - at(t1x, t1y, t1z, -stride)) / (2 * stride);
	const int64_t g2 = (at(t2x, t2y, t2z, stride) - at(t2x, t2y, t2z, -stride)) / (2 * stride);
	f.slope = { (t1x * g1 + t2x * g2) >> FRAC, (t1y * g1 + t2y * g2) >> FRAC, (t1z * g1 + t2z * g2) >> FRAC };
	return f;
}

} // namespace terragen
