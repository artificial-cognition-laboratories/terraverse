// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The coarse levels' cut off a lattice (sprint 141, phase 6): their valleys
// are hundreds of blocks wide, so a column reads them between the nodes round
// it, each node cut exactly, kept by the thread that read it. Only the finer
// levels are cut column by column; the coarse are still visited for their
// water, whose line is exact.
#include "library/world/terragen/src/base/lattice.h"
#include "library/world/terragen/src/land/relief/amplify.h"
#include "library/world/terragen/src/land/streams/streams.h"
#include "library/world/terragen/src/land/streams/streams_detail.h"
#include "library/world/terragen/src/planet/grid/grid.h"

namespace terragen {

using namespace streams;

namespace {

constexpr size_t KEPT = 4096;
// This thread's nodes, of one Streams at a time; each with the land before
// the cut (the surface it was cut from)
struct Lattice
{
	uint64_t owner = 0;
	struct Node
	{
		uint64_t key = UINT64_MAX;
		int64_t top = 0;
		Streams::Coarse c;
	};
	std::array<Node, KEPT> nodes;
};
thread_local Lattice kept;

uint64_t mixKey(uint64_t v)
{
	v ^= v >> 31;
	v *= 0x7fb5d329728ea185ull;
	v ^= v >> 27;
	return v;
}

} // namespace

Streams::Coarse Streams::coarseAt(const Place &p, int64_t above) const
{
	const lattice::Cell cell = lattice::cellOf(p, m_coarse_nodes);
	Lattice &k = kept;
	if (k.owner != m_owner) {
		k.nodes = {};
		k.owner = m_owner;
	}
	const auto node = [&](int64_t di, int64_t dj) -> Lattice::Node {
		const uint64_t key = cell.key(di, dj);
		Lattice::Node &n = k.nodes[mixKey(key) % KEPT];
		if (n.key != key) {
			const Place at = lattice::nodeAt(cell.face, cell.i + di, cell.j + dj, m_coarse_nodes);
			n.key = key;
			n.top = ((int64_t)m_amplifier.field(at).base * m_height >> FRAC) + mulShift(depth(here(toV(at)), 0), UP, FRAC);
			n.c = coarseExact(at);
		}
		return n;
	};
	const Lattice::Node n00 = node(0, 0), n10 = node(1, 0), n01 = node(0, 1), n11 = node(1, 1);
	// (the column's own surface over the nodes' carries the cut with it)
	const int64_t shift = above - lattice::lerp(cell, n00.top, n10.top, n01.top, n11.top);
	return { lattice::lerp(cell, n00.c.land, n10.c.land, n01.c.land, n11.c.land) + shift,
		lattice::lerp(cell, n00.c.lowest, n10.c.lowest, n01.c.lowest, n11.c.lowest) + shift };
}

Streams::Coarse Streams::coarseExact(const Place &p) const
{
	const V v = toV(p);
	const int64_t top = ((int64_t)m_amplifier.field(p).base * m_height >> FRAC) + mulShift(depth(here(v), 0), UP, FRAC);
	const Cut c = cut(v, { /* above */ top, /* upto */ m_coarse_levels, /* wet */ nullptr, /* within */ 0, /* lists */ nullptr, /* coarse */ nullptr,
			/* stage */ stages::Stage::StreamsLattice });
	// (uncut, its lowest is its land: so a column between cut and uncut fades)
	return { c.land, c.lowest == INT64_MAX ? c.land : c.lowest };
}

int64_t Streams::carve(const V &p, int upto) const
{
	// (exact, not off the lattices: a branch's points are scattered, each
	// read once, where a lattice's four nodes would each be worked out)
	const int64_t top = ((int64_t)m_amplifier.smooth(m_grid.eroded, toPlace(p)) * m_height >> FRAC) + mulShift(depth(here(p), 0), UP, FRAC);
	return cut(p, { /* above */ top, /* upto */ upto, /* wet */ nullptr, /* within */ 0, /* lists */ nullptr, /* coarse */ nullptr,
			/* stage */ stages::Stage::StreamsUnder }).land;
}

} // namespace terragen
