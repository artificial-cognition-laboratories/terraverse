// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/genes/genes.h"
#include "library/universe/entities/fauna/faunagen/src/plan/plan.h"
#include <algorithm>

namespace fauna {

namespace {
// How far an individual's gene strays from its creature's, of the gene's range either way.
constexpr float INDIVIDUAL_SPREAD = 0.03f;

float unit(uint64_t &state);
} // namespace

Creature individual(const Creature &c, uint32_t seed)
{
	if (seed == 0)
		return c;
	const PlanRow &r = row(c.plan);
	Creature out = c;
	uint64_t state = 0x9e3779b97f4a7c15ull * (uint64_t(seed) + 1);
	for (size_t i = 0; i < out.genes.size() && i < r.genes.size(); i++) {
		const GeneSpec &g = r.genes[i];
		const float moved = out.genes[i] + (unit(state) * 2 - 1) * INDIVIDUAL_SPREAD * (g.hi - g.lo);
		out.genes[i] = std::clamp(moved, g.lo, g.hi);
	}
	return out;
}

namespace {
// splitmix64, as a share 0..1
float unit(uint64_t &state)
{
	uint64_t z = (state += 0x9e3779b97f4a7c15ull);
	z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
	z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
	z ^= z >> 31;
	return float(z >> 40) / float(1ull << 24);
}
} // namespace

} // namespace fauna
