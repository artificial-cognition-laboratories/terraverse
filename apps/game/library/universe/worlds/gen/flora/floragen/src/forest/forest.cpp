// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/forest/forest.h"
#include "library/universe/worlds/gen/flora/floragen/src/common/maths.h"
#include "library/universe/worlds/gen/flora/floragen/src/genes/presets.h"
#include "library/universe/worlds/gen/flora/floragen/src/grow/grow.h"
#include <algorithm>
#include <stdexcept>
#include <vector>

namespace flora {

namespace {

// a lineage's layer by its height where it does best (Forest::Layer), the tallest first (the sward's isn't by height)
const fix LAYER_FROM[] = { toFix(10), toFix(3), R(50), 0 };
constexpr int BY_HEIGHT = (int)Forest::Layer::Sward;
static_assert(sizeof(LAYER_FROM) / sizeof(LAYER_FROM[0]) == BY_HEIGHT, "a height for each layer but the sward");
/*
	A community: over a region one or two lineages hold the ground (where its region field is high a lineage is
	dominant, cubed so few are at once), and within it, clumps of the rest (a parent seeds round itself). A lineage
	that fits the site badly loses, however dominant (its fit squared).
*/
struct Scales
{
	int32_t region, clump; // blocks across
};
const Scales SCALES[] = { { 1024, 24 }, { 768, 16 }, { 512, 10 }, { 384, 8 }, { 256, 6 } }; // by layer
static_assert(sizeof(SCALES) / sizeof(SCALES[0]) == (size_t)Forest::Layer::Count, "a scale for each layer");
/*
	A spot's weights: how well a lineage does there against the best that does (to the FIT_POWER: where few do well they
	win), how much its region's community holds it (to the REGION_POWER: a region of a kilometre or so has its dozen,
	the rest barely there, RARE), and its clumps (a parent seeds round itself, CLUMP_FLOOR between them)
*/
const int FIT_POWER = 8, REGION_POWER = 18;
const fix RARE = R(0), CLUMP_FLOOR = R(10);
const uint32_t CLUMP_SALT = 0x9e3779b9u, DRAW_SALT = 0x51ed270bu;
// the planet in patches this many to a unit of its radius (each axis of the unit vector): a patch's lineages are those
// homed near enough it, worked out once (FITS_KEPT, then let go)
const int32_t PATCHES = 32;
const size_t FITS_KEPT = 20000;
// where a spot is, as its lineages' homes are weighed: rounded to this many steps to the radius (~400 blocks on a
// planet 100 km round), so readers whose columns place it a hair apart (the far view's, the generator's) agree
const int32_t WHERE_STEPS = 256;
const size_t KEPT = 4000;        // grown plants kept before they're all let go

uint32_t hash2(int32_t x, int32_t z, uint32_t seed) { return hash3(x, 0, z, seed); }

// Where a spot falls on a lattice `cell` blocks across: its cell, and how far across it (smoothed). The same for every
// lineage a spot weighs, so worked out once a spot (its divides, each lineage's, were most of choosing's patches)
struct Lattice
{
	int32_t ix, iz;
	fix tx, tz;
};
Lattice latticeOf(int32_t x, int32_t z, int32_t cell)
{
	const auto floorDiv = [](int32_t a, int32_t b) { return a >= 0 ? a / b : -((-a + b - 1) / b); };
	const int32_t ix = floorDiv(x, cell), iz = floorDiv(z, cell);
	return { ix, iz, smooth(ratio(x - ix * cell, cell)), smooth(ratio(z - iz * cell, cell)) };
}

// −log₂ of a draw in (0, 1] (fixed: 1..ONE, every one it can be), each worked out once by terragen::log2 itself: the
// race's times, a log a lineage a spot, were a sixth of choosing (sprint 148)
fix minusLog2(fix u)
{
	static const std::vector<fix> table = [] {
		std::vector<fix> t((size_t)ONE + 1, 0);
		for (fix v = 1; v <= ONE; v++)
			t[(size_t)v] = -terragen::log2(v);
		return t;
	}();
	return table[(size_t)u];
}

// A field smooth 0..1 over blocks, a lattice's cell across, by its seed
fix patches(const Lattice &l, uint32_t seed)
{
	const auto at = [&](int32_t cx, int32_t cz) { return (fix)(hash2(cx, cz, seed) >> 16); };
	return lerp(lerp(at(l.ix, l.iz), at(l.ix + 1, l.iz), l.tx), lerp(at(l.ix, l.iz + 1), at(l.ix + 1, l.iz + 1), l.tx), l.tz);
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
	{ &Site::fertility, 0, ONE, 2 },
	{ &Site::wind, 0, ONE, 1 },
	{ &Site::light, 0, ONE, 4 },
	{ &Site::slope, -toFix(1) / 2, toFix(2), 4 }, // (flat (its middle under 0: none), gentle, steep, a cliff)
};
const uint32_t DEPTHS = 4, DEPTH_STEP = 2; // blocks of soil, 0..7, in pairs

uint32_t bitsOf(uint32_t steps) { return steps <= 1 ? 0 : 1 + bitsOf(steps / 2); }

} // namespace

Forest::Forest(uint32_t world_seed, const Table &species) : m_seed(world_seed), m_lineages(lineagesOf(world_seed, species))
{
	static_assert(SPECIES_MOST * KIN <= 1 << (31 - LINEAGE_SHIFT), "a plant's id holds every lineage");
	for (size_t i = 0; i < m_lineages.size(); i++) {
		const Lineage &l = m_lineages[i];
		if (l.preset < 0 || l.cover.on)
			continue; // (a gone species' grows nowhere; covers are the ground's, not a plant's)
		const Layer layer = preset::rows()[(size_t)l.preset].sward ? Layer::Sward : layerOf(l.genes[(int)Gene::Height]);
		m_layers[(size_t)layer].push_back((int)i);
	}
}

Forest::Layer Forest::layerOf(fix height)
{
	for (int k = 0; k < BY_HEIGHT; k++)
		if (height >= LAYER_FROM[k])
			return (Layer)k;
	return Layer::Herb;
}

template <class Each>
void Forest::weigh(Layer layer, const Site &site, const Spot &spot, bool clumps, Each &&each) const
{
	const Scales &scale = SCALES[(int)layer];
	std::array<fix, 3> where;
	for (int k = 0; k < 3; k++)
		where[k] = (fix)((int64_t)roundInt(spot.where[k] * WHERE_STEPS) * ONE / WHERE_STEPS);
	const Fits fits = fitting(layer, site, where);
	// each that lives here weighed: how well it does against the best that does (to the FIT_POWER: where few do well,
	// they win), how near its home this is, how common its stands are here, its clumps
	fix best = 1;
	for (const Fit &f : *fits)
		best = std::max(best, f.fit);
	const auto power = [](fix v, int n) { // (by squaring)
		fix out = ONE;
		for (; n; n >>= 1, v = mul(v, v))
			if (n & 1)
				out = mul(out, v);
		return out;
	};
	const Lattice regions = latticeOf(spot.x, spot.z, scale.region), clumped = latticeOf(spot.x, spot.z, scale.clump);
	for (const Fit &f : *fits) {
		const Lineage &l = m_lineages[f.lineage];
		fix away = 0; // (its distance from home, squared, of its range's)
		for (int k = 0; k < 3; k++) {
			const fix d = where[k] - l.home[k];
			away += mul(d, d);
		}
		away = div(away, mul(l.range, l.range));
		const fix home = away >= ONE ? 0 : power(ONE - away, 2);
		const fix fits_here = mul(power(div(f.fit, best), FIT_POWER), home);
		if (fits_here <= 0)
			continue; // (nothing to it: its stands' noise not worked out)
		const fix region = RARE + power(patches(regions, l.seed), REGION_POWER);
		// (averaged away, a clump's the same for every lineage: left out, as a share's of their sum)
		const fix clump = clumps ? CLUMP_FLOOR + power(patches(clumped, l.seed ^ CLUMP_SALT), 2) : ONE;
		// (in 1/65 536ths of 1/65 536ths: the product's small, kept to the int64 it's summed in)
		const int64_t weight = (int64_t)fits_here * mul(region, clump) / 256;
		if (weight > 0)
			each(f.lineage, weight);
	}
}

// One drawn by a race (each its own draw from the spot's roll, its time to win −log₂ of it over its weight; the soonest
// wins): as fair as drawing along their sum, and steady, as that isn't: a reader whose site is a hair off (a column
// read past its chunk, the far view's) moves the weights a little, and along a sum that moved where the roll fell for
// every lineage after
int Forest::choose(Layer layer, const Site &site, const Spot &spot) const
{
	int chosen = -1;
	int64_t soonest = INT64_MAX;
	weigh(layer, site, spot, true, [&](int lineage, int64_t weight) {
		const fix u = (fix)(hash3(spot.roll, (int32_t)layer, lineage, DRAW_SALT) >> 16) + 1; // (0, 1]
		const int64_t at = ((int64_t)minusLog2(u) << 24) / weight;
		if (at < soonest || (at == soonest && lineage < chosen)) {
			soonest = at;
			chosen = lineage;
		}
	});
	return chosen;
}

// (a race's winner is each as often as its weight is of their sum)
std::vector<Forest::Share> Forest::mix(Layer layer, const Site &site, const Spot &spot, bool clumps) const
{
	std::vector<std::pair<int64_t, int>> weights;
	weigh(layer, site, spot, clumps, [&](int lineage, int64_t weight) { weights.emplace_back(weight, lineage); });
	const size_t kept = std::min(weights.size(), MIXED);
	std::partial_sort(weights.begin(), weights.begin() + (ptrdiff_t)kept, weights.end(),
			[](const auto &a, const auto &b) { return a.first > b.first || (a.first == b.first && a.second < b.second); });
	double sum = 0;
	for (size_t k = 0; k < kept; k++)
		sum += (double)weights[k].first;
	std::vector<Share> out;
	out.reserve(kept);
	for (size_t k = 0; k < kept; k++)
		out.push_back({ weights[k].second, (float)((double)weights[k].first / sum) });
	return out;
}

int32_t Forest::clumpOf(Layer layer)
{
	return SCALES[(int)layer].clump;
}

// The lineages of a layer that live at a site as its plants grow from it (rounded: Forest::idOf) and are homed near
// enough its patch of the planet to be found there, and how well each does: worked out once a site and patch (every
// lineage's traits, a spot at a time, were most of choosing)
Forest::Fits Forest::fitting(Layer layer, const Site &site, const std::array<fix, 3> &where) const
{
	std::array<int32_t, 3> patch;
	for (int k = 0; k < 3; k++)
		patch[k] = floorInt(where[k] * PATCHES);
	// (7 bits each patch's axis, −33..33 made 31..97; 3 the layer)
	static_assert((int)Layer::Count <= 8, "a layer in the key's three bits");
	const uint64_t key = (uint64_t)(idOf(0, site, 0) >> INDIVIDUAL_BITS) << 24 | (uint64_t)(patch[0] + 64) << 17 | (uint64_t)(patch[1] + 64) << 10 |
			(uint64_t)(patch[2] + 64) << 3 | (uint64_t)layer;
	{
		std::shared_lock<std::shared_mutex> hold(m_fits_lock);
		if (const auto found = m_fits.find(key); found != m_fits.end())
			return found->second;
	}
	// (near enough: within its range of some point of the patch; the patch's middle, and its half-diagonal over)
	std::array<fix, 3> middle;
	for (int k = 0; k < 3; k++)
		middle[k] = (fix)(((int64_t)patch[k] * 2 + 1) * ONE / (2 * PATCHES));
	const fix margin = (fix)(ONE * 87 / 100 / PATCHES); // (√3 / 2 of a patch)
	const Site rounded = siteOf(idOf(0, site, 0));
	auto out = std::make_shared<std::vector<Fit>>();
	for (const int i : m_layers[(size_t)layer]) {
		const Lineage &l = m_lineages[i];
		fix away = 0;
		for (int k = 0; k < 3; k++) {
			const fix d = middle[k] - l.home[k];
			away += mul(d, d);
		}
		const fix reach = l.range + margin;
		if (away >= mul(reach, reach))
			continue;
		const Traits t = traits(l, rounded);
		if (t.lives)
			out->push_back({ i, div(t.gene(Gene::Height), l.genes[(int)Gene::Height]) });
	}
	std::unique_lock<std::shared_mutex> hold(m_fits_lock);
	if (m_fits.size() >= FITS_KEPT)
		m_fits.clear(); // (each held by whoever asked: let go of here only)
	return m_fits.emplace(key, std::move(out)).first->second;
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
	return ((uint32_t)lineage << LINEAGE_SHIFT) | (id << INDIVIDUAL_BITS) | (roll % INDIVIDUALS);
}

Site Forest::siteOf(uint32_t id)
{
	Site site;
	uint32_t at = (id & ((1u << LINEAGE_SHIFT) - 1)) >> INDIVIDUAL_BITS;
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
	const Lineage &l = m_lineages.at(lineageOf(id));
	if (l.preset < 0) {
		Traits none{};
		none.lives = false; // (a gone species': its plants in the map aren't grown or drawn)
		return none;
	}
	return traits(l, siteOf(id));
}

std::shared_ptr<const Grown> Forest::grown(uint32_t id) const
{
	std::promise<std::shared_ptr<const Grown>> growing;
	std::shared_future<std::shared_ptr<const Grown>> grown;
	bool mine = false;
	{
		std::lock_guard<std::mutex> lock(m_lock);
		if (const auto found = m_grown.find(id); found != m_grown.end()) {
			grown = found->second;
		} else {
			if (m_grown.size() >= KEPT)
				m_grown.clear(); // (whoever's waiting holds their own future)
			mine = true;
			grown = growing.get_future().share();
			m_grown.emplace(id, grown);
		}
	}
	if (mine) {
		try {
			const uint32_t individual = id & (INDIVIDUALS - 1);
			growing.set_value(std::make_shared<const Grown>(flora::grown(traitsOf(id), m_lineages.at(lineageOf(id)).seed + individual * 7919u, Parts::Wood)));
		} catch (...) {
			growing.set_exception(std::current_exception());
			std::lock_guard<std::mutex> lock(m_lock);
			m_grown.erase(id); // (asked again, tried again)
		}
	}
	return grown.get(); // (another's still growing: waited for, outside the lock)
}

std::shared_ptr<const Graph> Forest::graph(uint32_t id) const
{
	{
		std::lock_guard<std::mutex> lock(m_lock);
		if (const auto found = m_grown.find(id); found != m_grown.end() &&
				found->second.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
			const std::shared_ptr<const Grown> g = found->second.get();
			return { g, &g->graph };
		}
		if (const auto found = m_graphs.find(id); found != m_graphs.end())
			return found->second;
	}
	// only its graph: what it's drawn from (the wood the map holds, Grown's voxels, isn't wanted here, and was most
	// of the work)
	// (as grown(): none for a plant that can't live there, or a cover's)
	const Traits t = traitsOf(id);
	const uint32_t individual = id & (INDIVIDUALS - 1);
	auto fresh = std::make_shared<const Graph>(t.lives && !t.cover.on ? flora::graph(t, m_lineages.at(lineageOf(id)).seed + individual * 7919u) : Graph{});
	std::lock_guard<std::mutex> lock(m_lock);
	if (m_graphs.size() >= KEPT)
		m_graphs.clear();
	return m_graphs.emplace(id, fresh).first->second;
}


} // namespace flora
