// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/life/flora/forest/forest.h"
#include "library/life/flora/common/maths.h"
#include "library/life/flora/grow/grow.h"
#include <stdexcept>

namespace flora {

namespace {

const fix TREE_FROM = toFix(3);  // a lineage this tall where it does best stands at tree spots
/*
	A community: over a region one or two lineages hold the ground (where its region field is high a lineage is
	dominant, cubed so few are at once), and within it, clumps of the rest (a parent seeds round itself). A lineage
	that fits the site badly loses, however dominant (its fit squared).
*/
struct Scales
{
	int32_t region, clump; // blocks across
};
const Scales TREES{ 192, 24 }, GROUND{ 96, 10 };
const fix HELD = R(12), DOMINANT = R(68), CLUMPED = R(20); // a score's floor, its region's share, its clump's
const fix JITTER = R(2);         // (ties break by the spot's roll: little, or every edge between two woods is speckled)
const uint32_t CLUMP_SALT = 0x9e3779b9u;
const size_t KEPT = 4000;        // grown plants kept before they're all let go

uint32_t hash2(int32_t x, int32_t z, uint32_t seed) { return hash3(x, 0, z, seed); }

// Smooth 0..1 over blocks, `cell` across.
fix patches(int32_t x, int32_t z, uint32_t seed, int32_t cell)
{
	const auto floorDiv = [](int32_t a, int32_t b) { return a >= 0 ? a / b : -((-a + b - 1) / b); };
	const int32_t ix = floorDiv(x, cell), iz = floorDiv(z, cell);
	const fix tx = smooth(ratio(x - ix * cell, cell)), tz = smooth(ratio(z - iz * cell, cell));
	const auto at = [&](int32_t cx, int32_t cz) { return (fix)(hash2(cx, cz, seed) >> 16); };
	return lerp(lerp(at(ix, iz), at(ix + 1, iz), tx), lerp(at(ix, iz + 1), at(ix + 1, iz + 1), tx), tz);
}

/*
	A site, coarsely: each of what the id keeps, in so many steps over its
	range. Rounding back gives each step's middle; what's not kept is the
	usual (Site's defaults).
*/
struct Step
{
	fix Site::*field;
	fix lo, hi;
	uint32_t steps; // a power of two
};
const Step STEPS[] = {
	{ &Site::heat, -ONE, ONE, 16 },
	{ &Site::wet, -ONE, ONE, 16 },
	{ &Site::season, -ONE, ONE, 4 },
	{ &Site::fertility, 0, ONE, 4 },
	{ &Site::wind, 0, ONE, 4 },
	{ &Site::light, 0, ONE, 4 },
	{ &Site::slope, -toFix(1) / 2, toFix(2), 4 }, // (flat (its middle under 0: none), gentle, steep, a cliff)
};
const uint32_t DEPTHS = 4, DEPTH_STEP = 2; // blocks of soil, 0..7, in pairs

uint32_t bitsOf(uint32_t steps) { return steps <= 1 ? 0 : 1 + bitsOf(steps / 2); }

} // namespace

Forest::Forest(uint32_t world_seed) : m_seed(world_seed)
{
	m_lineages = lineages(world_seed, (int)presets().size() * PER_PRESET);
	if (m_lineages.size() > 1u << (31 - LINEAGE_SHIFT))
		throw std::logic_error("flora: more lineages than a plant's id holds");
	for (size_t i = 0; i < m_lineages.size(); i++) {
		const Lineage &l = m_lineages[i];
		if (l.cover.on)
			continue; // (covers are the ground's, not a plant's)
		(l.genes[(int)Gene::Height] >= TREE_FROM ? m_trees : m_ground).push_back((int)i);
	}
}

int Forest::choose(Layer layer, const Site &site, int32_t x, int32_t z, uint32_t roll) const
{
	int best = -1;
	fix score = 0;
	const Scales &scale = layer == Layer::Trees ? TREES : GROUND;
	for (const int i : layer == Layer::Trees ? m_trees : m_ground) {
		const Lineage &l = m_lineages[i];
		const Traits t = traits(l, site);
		if (!t.lives)
			continue;
		// how near its full height it grows here, and how strongly its stands hold the spot
		const fix fit = div(t.gene(Gene::Height), l.genes[(int)Gene::Height]);
		const fix region = patches(x, z, l.seed, scale.region);
		const fix held = HELD + mul(DOMINANT, mul(region, mul(region, region))) + mul(CLUMPED, patches(x, z, l.seed ^ CLUMP_SALT, scale.clump));
		const fix s = mul(mul(fit, fit), held) + mul(JITTER, (fix)(hash2(i, 0, roll) >> 16));
		if (s > score) {
			score = s;
			best = i;
		}
	}
	return best;
}

uint32_t Forest::idOf(int lineage, const Site &site, uint32_t roll)
{
	uint32_t id = 0;
	for (const Step &st : STEPS) {
		const fix v = clamp(site.*st.field, st.lo, st.hi);
		const uint32_t step = std::min<uint32_t>(st.steps - 1, (uint32_t)((int64_t)(v - st.lo) * st.steps / (st.hi - st.lo)));
		id = (id << bitsOf(st.steps)) | step;
	}
	id = (id << bitsOf(DEPTHS)) | (uint32_t)std::clamp<int32_t>(site.depth / DEPTH_STEP, 0, DEPTHS - 1);
	id = (id << 1) | site.bank;
	return ((uint32_t)lineage << LINEAGE_SHIFT) | (id << 3) | (roll % INDIVIDUALS);
}

Site Forest::siteOf(uint32_t id)
{
	Site site;
	uint32_t at = (id & ((1u << LINEAGE_SHIFT) - 1)) >> 3;
	site.bank = at & 1;
	at >>= 1;
	site.depth = (int32_t)(at & (DEPTHS - 1)) * DEPTH_STEP + DEPTH_STEP / 2;
	at >>= bitsOf(DEPTHS);
	for (int i = (int)(sizeof(STEPS) / sizeof(STEPS[0])) - 1; i >= 0; i--) {
		const Step &st = STEPS[i];
		const uint32_t step = at & (st.steps - 1);
		at >>= bitsOf(st.steps);
		site.*st.field = st.lo + (fix)((int64_t)(st.hi - st.lo) * (2 * step + 1) / (2 * st.steps));
	}
	return site;
}

Traits Forest::traitsOf(uint32_t id) const
{
	return traits(m_lineages.at(lineageOf(id)), siteOf(id));
}

std::shared_ptr<const Grown> Forest::grown(uint32_t id) const
{
	{
		std::lock_guard<std::mutex> lock(m_lock);
		const auto found = m_grown.find(id);
		if (found != m_grown.end())
			return found->second;
	}
	// (grown outside the lock: two threads may grow the same one, and keep the same)
	const uint32_t individual = id & 7;
	auto fresh = std::make_shared<const Grown>(flora::grown(traitsOf(id), m_lineages.at(lineageOf(id)).seed + individual * 7919u));
	std::lock_guard<std::mutex> lock(m_lock);
	if (m_grown.size() >= KEPT)
		m_grown.clear();
	return m_grown.emplace(id, fresh).first->second;
}

std::shared_ptr<const Plant> Forest::plant(uint32_t id) const
{
	const std::shared_ptr<const Grown> g = grown(id);
	return { g, &g->voxels };
}

std::shared_ptr<const Graph> Forest::graph(uint32_t id) const
{
	{
		std::lock_guard<std::mutex> lock(m_lock);
		if (const auto found = m_grown.find(id); found != m_grown.end())
			return { found->second, &found->second->graph };
		if (const auto found = m_graphs.find(id); found != m_graphs.end())
			return found->second;
	}
	// only its graph: what it's drawn from (the wood the map holds, Grown's voxels, isn't wanted here, and was most
	// of the work)
	// (as grown(): none for a plant that can't live there, or a cover's)
	const Traits t = traitsOf(id);
	const uint32_t individual = id & 7;
	auto fresh = std::make_shared<const Graph>(t.lives && !t.cover.on ? flora::graph(t, m_lineages.at(lineageOf(id)).seed + individual * 7919u) : Graph{});
	std::lock_guard<std::mutex> lock(m_lock);
	if (m_graphs.size() >= KEPT)
		m_graphs.clear();
	return m_graphs.emplace(id, fresh).first->second;
}


} // namespace flora
