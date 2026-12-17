// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/terragen/src/land/rivers/warp.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/lattice.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/noise.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/grid/grid.h"
#include <atomic>

namespace terragen {

namespace {

constexpr size_t KEPT = 2048;
// This thread's nodes, of one Warp at a time
struct Kept
{
	uint64_t owner = 0;
	struct Node
	{
		uint64_t key = UINT64_MAX;
		std::array<fix, 3> f{};
	};
	std::array<Node, KEPT> nodes;
};
thread_local Kept kept;

uint64_t nextOwner()
{
	static std::atomic<uint64_t> next{ 1 };
	return next++;
}

uint64_t mixKey(uint64_t v)
{
	v ^= v >> 31;
	v *= 0x7fb5d329728ea185ull;
	v ^= v >> 27;
	return v;
}

} // namespace

Warp::Warp(Opts o) :
	m_seed(o.seed), m_meander(o.meander), m_nodes(lattice::nodesFor(o.radius, STEP)), m_owner(nextOwner())
{}

std::array<fix, 3> Warp::at(const Place &p, int64_t width) const
{
	if (width > (STEP << FRAC))
		return exact(p);
	const lattice::Cell cell = lattice::cellOf(p, m_nodes);
	Kept &k = kept;
	if (k.owner != m_owner) {
		k.nodes = {};
		k.owner = m_owner;
	}
	const auto node = [&](int64_t di, int64_t dj) {
		const uint64_t key = cell.key(di, dj);
		Kept::Node &n = k.nodes[mixKey(key) % KEPT];
		if (n.key != key) {
			n.key = key;
			n.f = exact(lattice::nodeAt(cell.face, cell.i + di, cell.j + dj, m_nodes));
		}
		return n.f;
	};
	const std::array<fix, 3> f00 = node(0, 0), f10 = node(1, 0), f01 = node(0, 1), f11 = node(1, 1);
	std::array<fix, 3> out;
	for (size_t c = 0; c < 3; c++)
		out[c] = (fix)lattice::lerp(cell, f00[c], f10[c], f01[c], f11[c]);
	return out;
}

std::array<fix, 3> Warp::exact(const Place &p) const
{
	std::array<fix, 3> out;
	for (uint32_t k = 0; k < 3; k++)
		out[k] = fbm(p, m_seed + MEANDER + k, m_meander / 2, 2, HALF) / 3 + fbm(p, m_seed + MEANDER + 3 + k, m_meander * 2, 2, HALF) / 16;
	return out;
}

} // namespace terragen
