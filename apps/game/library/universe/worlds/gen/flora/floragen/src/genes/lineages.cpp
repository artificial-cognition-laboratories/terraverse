// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/genes/presets.h"
#include "library/universe/worlds/gen/flora/floragen/src/genes/species.h"
#include "library/universe/worlds/gen/flora/floragen/src/common/colour.h"
#include <algorithm>
#include <iterator>
#include <stdexcept>

namespace flora {

namespace {

std::string nameOf(uint32_t world, uint32_t own);
int presetFor(uint32_t own);
Lineage founder(uint32_t seed, uint32_t own, int i);
// How a lineage is drawn round its preset: toward which partner (−1 none), its ranges widened, and whether it may stray
enum class Strays { Some, None };
struct Draw
{
	int which, partner;
	bool widened;
	Strays strays;
};
Lineage drawn(uint32_t seed, uint32_t own, const Draw &how);
// How far descent goes: a few genes a step, now and then one leaping anywhere (a world's own lineages), or a step
// alone (a species' variant: its kin, sprint 176)
enum class Leaps { Some, None };
Lineage descendant(uint32_t seed, uint32_t own, const Lineage &parent, int index, Leaps leaps);
std::array<fix, 3> somewhere(uint32_t own, uint32_t from);
std::array<fix, 3> unit(std::array<fix, 3> p);
int partnerOf(int which, uint32_t own);
fix rangeHi(const preset::Row &row, Gene gene);

/*
	A world's lineages past the first of each preset (sprint 140): drawn by weight (the small plants most, where variety
	is seen; swards next; covers least), each blended a way toward another preset of its group (a broadleaf a little weeping), and
	every gene's range widened, so two of one preset differ as two species do, not two individuals.
*/
const fix BLENDS = R(60);   // of lineages, the share blended toward a partner
const fix BLEND_MOST = R(55);
const fix WIDEN = R(30);    // a range widened by this much of itself each way
const fix SMALL_BELOW = toFix(3); // a preset's tallest under this: a small plant's (weighted SMALL)
const uint32_t SMALL = 6, TALL = 3, COVER = 1, SWARD = 4;

// What bears fruit, and how: a preset's fruit (its size, how it hangs), and the share of its lineages that bear
struct Fruiting
{
	const char *preset;
	fix size[2], hang[2];
};
const Fruiting FRUITING[] = {
	{ "shrub", { R(6), R(14) }, { -ONE, R(-30) } },     // berries
	{ "broadleaf", { R(15), R(30) }, { -ONE, R(-60) } }, // tree fruit
	{ "flattop", { R(12), R(25) }, { -ONE, R(-50) } },
	{ "column", { R(10), R(20) }, { -ONE, R(-40) } },
	{ "weeping", { R(8), R(15) }, { -ONE, R(-60) } },
	{ "palm", { R(20), R(35) }, { -ONE, -ONE } },
	{ "fanpalm", { R(10), R(20) }, { -ONE, R(-70) } },
	{ "banana", { R(25), R(40) }, { -ONE, -ONE } },
	{ "grass", { R(8), R(15) }, { R(60), ONE } },       // grain
	{ "herb", { R(5), R(10) }, { -ONE, ONE } },
	{ "cactus", { R(10), R(20) }, { R(50), ONE } },
	{ "barrel", { R(8), R(15) }, { R(50), ONE } },
};
const fix BEARS = R(40);

// descent: each a few genes changed (CHANGES) a step each way (STEP of the gene's range), one in LEAPS anywhere in it
// (but what makes a plant the size and stuff it is: NO_LEAP); its tolerances nudged; its colours drifted
const int FOUNDERS = 8; // of each preset
const uint32_t CHANGES[2] = { 2, 4 }, LEAPS = 8, NEW_BLOOM = 4, FRUIT_TURNS = 8;
const fix STEP = R(12), NUDGE = R(5), DRIFT = R(20);
const Gene NO_LEAP[] = { Gene::Woody, Gene::Fleshy, Gene::Height, Gene::Low, Gene::Levels, Gene::Stems };
const uint32_t DESCENDS = (uint32_t)Gene::Count; // the genes descent changes: all (TF28: the foot's and the fruit's too)
// homes: how far a lineage is found round its own (a chord of the unit sphere: 0.35 on a 100 km planet is 35 km), and
// how far a descendant's is from its parent's, each way
const fix RANGE[2] = { R(50), R(90) }, WANDER = R(35);
// a world's species range further than its founders did: it holds a few hundred, not thousands (sprint 176)
const fix SPECIES_RANGE[2] = { R(95), R(160) };
const uint32_t FRUITS[] = { 0xe03030, 0x4a2a5a, 0x3a4a9a, 0xf08a20, 0xe8d040, 0x2a2030, 0xe070a0, 0xf0f0e0, 0x9a2040 };
const uint32_t GRAINS[] = { 0xd8b860, 0xc8a070, 0xa86a3a, 0xe0d090 };
// leaves tinted toward one of these a way: yellower, bluer, darker, olive, redder
const uint32_t TINTS[] = { 0xb8c840, 0x3a8a7a, 0x1f3a24, 0x7a7a3a, 0x8a5a3a, 0x9ab0a0 };
const fix TINT_MOST = R(45);

// One lineage in this many has one gene strayed outside its preset's range: worlds have their odd ones.
const uint32_t STRAYS = 3;
const fix STRAY = R(30); // how far, of the gene's whole range

// Colours a lineage's are drawn between two of.
const uint32_t BARKS[] = { 0x4f4338, 0x7a7670, 0x7a4a30, 0xd8d4c4, 0x2f2a26, 0x6a7058, 0x9a8a6a, 0x9a5a38 };
const uint32_t BLOOMS[] = { 0xf4f0e8, 0xf0a0c0, 0xf0d040, 0xe04a3a, 0x9a6ad8, 0x6a8af0, 0xf09030, 0xd84a9a };
const uint32_t AUTUMNS[] = { 0xd8b030, 0xd87a28, 0xb83a28, 0x8a6a38, 0xe0c850 };
const uint32_t ODD_LEAVES[] = { 0x6a9a8a, 0x8a4a3a, 0x9ab040, 0x7a8a9a, 0x5a2a3a };
const uint32_t VEINS[] = { 0xe8f0d0, 0xd8a0b0, 0xf0f0f0, 0x9ac050, 0x3a2a30 }; // pale, pink, white, lime, near black
const uint32_t ODD_LEAF = 5;
template <typename T, size_t N> constexpr uint32_t countOf(T (&)[N]) { return (uint32_t)N; }

// A lineage's name: a world has its own few sounds, and its plants are called in them.
const char *const ONSETS[] = { "b", "d", "f", "g", "h", "k", "l", "m", "n", "p", "r", "s", "t", "v", "w", "y", "z", "sh", "th", "br", "dr", "kr", "tr", "st", "" };
const char *const VOWELS[] = { "a", "e", "i", "o", "u", "ai", "ei", "ou", "ea" };
const char *const CODAS[] = { "", "", "n", "r", "l", "s", "th", "m" };

} // namespace

std::vector<Lineage> lineages(uint32_t seed, int count)
{
	std::vector<Lineage> out;
	const int presets = (int)preset::rows().size(), founders = presets * FOUNDERS;
	out.reserve(count);
	for (int i = 0; i < count; i++) {
		const uint32_t own = mix(seed, 0x464c4f52u + (uint32_t)i); // "FLOR"
		if (i < founders)
			out.push_back(founder(seed, own, i));
		else {
			const int parent = (int)(mix(own, 31) % (uint32_t)i);
			out.push_back(descendant(seed, own, out[parent], parent, Leaps::Some));
		}
	}
	return out;
}

Lineage sampled(int preset, uint32_t seed)
{
	if (preset < 0 || preset >= (int)preset::rows().size())
		throw std::out_of_range("flora::sampled: no preset " + std::to_string(preset));
	const uint32_t own = mix(seed, 0x53414d50u + (uint32_t)preset); // "SAMP"
	return drawn(seed, own, { /* which */ preset, /* partner */ -1, /* widened */ false, /* strays */ Strays::None });
}

Lineage homed(Lineage species, uint32_t own)
{
	species.home = somewhere(own, 5000);
	species.range = draw(own, 5100, SPECIES_RANGE[0], SPECIES_RANGE[1]);
	return species;
}

Lineage variantOf(uint32_t world_seed, uint32_t own, const Lineage &species, int index)
{
	Lineage l = descendant(world_seed, own, species, index, Leaps::None);
	l.name = species.name;
	l.range = species.range; // (kin range as their species does: a descendant's is clamped to a founder's)
	return l;
}

namespace {

// A lineage drawn round its preset (the first of each preset as it is), homed anywhere
Lineage founder(uint32_t seed, uint32_t own, int i)
{
	const int presets = (int)preset::rows().size();
	const int which = i < presets ? i : presetFor(own);
	// (the first of each preset is it as it is; the rest blended a way toward a partner of its group)
	return drawn(seed, own, { /* which */ which, /* partner */ i < presets ? -1 : partnerOf(which, own), /* widened */ i >= presets, /* strays */ Strays::Some });
}

// A lineage drawn as `how` says (a world's founders draw as they always have: their rolls are this order's)
Lineage drawn(uint32_t seed, uint32_t own, const Draw &how)
{
	const int which = how.which, partner = how.partner;
	const preset::Row &row = preset::rows()[which];
	const preset::Row *other = partner < 0 ? nullptr : &preset::rows()[partner];
	const fix blend = other ? draw(own, 9001, 0, BLEND_MOST) : 0;
	Lineage l{};
	l.seed = own;
	l.name = nameOf(seed, own);
	l.preset = which;
	l.cover = row.cover;
	l.sodden = row.sodden;
	l.stores = row.stores;
	l.evergreen = row.evergreen;
	l.wet_feet = row.wet_feet;
	uint32_t n = 0;
	const auto in = [&](fix lo, fix hi) { return draw(own, n++, lo, hi); };
	const auto roll = [&]() { return mix(own, 1000 + n++); };
	const auto among = [&](const uint32_t *palette, uint32_t size) {
		const uint32_t one = palette[roll() % size], other = palette[roll() % size];
		return colour::blend(one, other, in(0, ONE));
	};
	for (int g = 0; g < (int)Gene::Count; g++)
		l.genes[g] = GENES[g].usual;
	for (const preset::Range &r : row.genes) {
		const fix widen = how.widened ? mul(r.hi - r.lo, WIDEN) : 0;
		const GeneInfo &info = GENES[(int)r.gene];
		// (widened only so far as the gene goes; a preset's own range kept as it is, past it or not)
		const fix v = in(r.lo - widen, r.hi + widen);
		l.genes[(int)r.gene] = widen ? clamp(v, std::min(info.lo, r.lo), std::max(info.hi, r.hi)) : v;
	}
	if (other)
		for (int g = 0; g < (int)Gene::Count; g++) {
			fix theirs = GENES[g].usual;
			for (const preset::Range &r : other->genes)
				if ((int)r.gene == g)
					theirs = draw(own, 9100 + g, r.lo, r.hi);
			l.genes[g] = lerp(l.genes[g], theirs, blend);
		}
	// the odd one: a gene pushed past its kind's range
	if (roll() % STRAYS == 0 && how.strays == Strays::Some) {
		const int g = (int)row.genes[roll() % row.genes.size()].gene;
		const GeneInfo &info = GENES[g];
		l.genes[g] = clamp(l.genes[g] + mul(mul(info.hi - info.lo, STRAY), in(-ONE, ONE)), info.lo, info.hi);
	}
	for (int g = 0; g < (int)Gene::Count; g++)
		if (GENES[g].whole)
			l.genes[g] = toFix(roundInt(l.genes[g]));
	l.cold = in(row.cold[0], row.cold[1]);
	l.dry = in(row.dry[0], row.dry[1]);
	l.shade = in(row.shade[0], row.shade[1]);
	if (other) {
		l.cold = lerp(l.cold, other->cold[0] + (other->cold[1] - other->cold[0]) / 2, blend);
		l.dry = lerp(l.dry, other->dry[0] + (other->dry[1] - other->dry[0]) / 2, blend);
		l.shade = lerp(l.shade, other->shade[0] + (other->shade[1] - other->shade[0]) / 2, blend);
	}
	if (row.cover.on)
		l.cover.tufted = row.cover.tufted;
	l.colours.bark = among(BARKS, countOf(BARKS));
	l.colours.leaf = colour::blend(row.leaf[0], row.leaf[1], in(0, ONE));
	l.colours.leaf = colour::blend(l.colours.leaf, TINTS[roll() % countOf(TINTS)], in(0, TINT_MOST));
	if (roll() % ODD_LEAF == 0)
		l.colours.leaf = colour::blend(l.colours.leaf, ODD_LEAVES[roll() % countOf(ODD_LEAVES)], R(65));
	l.colours.vein = colour::blend(l.colours.leaf, VEINS[roll() % countOf(VEINS)], in(R(45), R(85)));
	l.colours.bloom = BLOOMS[roll() % countOf(BLOOMS)];
	l.colours.autumn = among(AUTUMNS, countOf(AUTUMNS));
	// fruit: some of the kinds that bear do, each its own
	l.colours.fruit = l.colours.bloom;
	for (const Fruiting &f : FRUITING)
		if (std::string(f.preset) == row.preset.id && in(0, ONE) < BEARS) {
			l.genes[(int)Gene::Fruit] = in(R(25), R(90));
			l.genes[(int)Gene::Berry] = in(f.size[0], f.size[1]);
			l.genes[(int)Gene::Hang] = in(f.hang[0], f.hang[1]);
			l.colours.fruit = l.genes[(int)Gene::Hang] > HALF ? among(GRAINS, countOf(GRAINS)) : among(FRUITS, countOf(FRUITS));
		}
	// a grass's heads are its grain's colour, whatever it bears
	if (row.sward)
		l.colours.fruit = among(GRAINS, countOf(GRAINS));
	l.home = somewhere(own, 5000);
	l.range = draw(own, 5100, RANGE[0], RANGE[1]);
	// its foot and its fruit's form, by draws of their own (so the rest are drawn as they were)
	for (const auto *late : { &preset::foot(which), &preset::fruit(which) })
		for (const preset::Range &r : *late) {
			const fix v = draw(own, 7000 + (uint32_t)r.gene, r.lo, r.hi);
			l.genes[(int)r.gene] = GENES[(int)r.gene].whole ? toFix(roundInt(v)) : v;
		}
	return l;
}

// A lineage descended from `parent`: a few genes changed a step (now and then one leaps), its tolerances nudged (so a
// line spreads into new climates), its colours drifted, and its home moved a way from its parent's
Lineage descendant(uint32_t seed, uint32_t own, const Lineage &parent, int index, Leaps leaps)
{
	Lineage l = parent;
	l.seed = own;
	l.name = nameOf(seed, own);
	l.parent = index;
	uint32_t n = 0;
	const auto in = [&](fix lo, fix hi) { return draw(own, n++, lo, hi); };
	const auto roll = [&]() { return mix(own, 1000 + n++); };
	const int changes = (int)(CHANGES[0] + roll() % (CHANGES[1] - CHANGES[0] + 1));
	for (int k = 0; k < changes; k++) {
		const int g = (int)(roll() % DESCENDS);
		const GeneInfo &info = GENES[g];
		const bool fixed = std::find(std::begin(NO_LEAP), std::end(NO_LEAP), (Gene)g) != std::end(NO_LEAP);
		fix v = !fixed && roll() % LEAPS == 0 && leaps == Leaps::Some ? in(info.lo, info.hi) : l.genes[g] + mul(info.hi - info.lo, in(-STEP, STEP));
		v = clamp(v, info.lo, info.hi);
		l.genes[g] = info.whole ? toFix(roundInt(v)) : v;
	}
	l.cold = clamp(l.cold + in(-NUDGE, NUDGE), 0, ONE);
	l.dry = clamp(l.dry + in(-NUDGE, NUDGE), 0, ONE);
	l.shade = clamp(l.shade + in(-NUDGE, NUDGE), 0, ONE);
	l.colours.leaf = colour::blend(l.colours.leaf, TINTS[roll() % countOf(TINTS)], in(0, DRIFT));
	l.colours.bark = colour::blend(l.colours.bark, BARKS[roll() % countOf(BARKS)], in(0, DRIFT));
	if (roll() % NEW_BLOOM == 0)
		l.colours.bloom = BLOOMS[roll() % countOf(BLOOMS)];
	// it starts or stops bearing now and then (only a kind that bears at all)
	if (roll() % FRUIT_TURNS == 0) {
		const std::string kind = preset::rows()[l.preset].preset.id;
		for (const Fruiting &f : FRUITING)
			if (kind == f.preset) {
				const bool bears = l.genes[(int)Gene::Fruit] > 0;
				l.genes[(int)Gene::Fruit] = bears ? 0 : in(R(25), R(90));
				if (!bears) {
					l.genes[(int)Gene::Berry] = in(f.size[0], f.size[1]);
					l.genes[(int)Gene::Hang] = in(f.hang[0], f.hang[1]);
					l.colours.fruit = l.genes[(int)Gene::Hang] > HALF ? GRAINS[roll() % countOf(GRAINS)] : FRUITS[roll() % countOf(FRUITS)];
				}
			}
	}
	std::array<fix, 3> moved = parent.home;
	for (fix &c : moved)
		c += in(-WANDER, WANDER);
	l.home = unit(moved);
	l.range = clamp(mul(parent.range, in(R(85), R(115))), RANGE[0], RANGE[1]);
	return l;
}

// A point anywhere on the planet, evenly: a draw in the cube kept if it's in the ball, made a unit
std::array<fix, 3> somewhere(uint32_t own, uint32_t from)
{
	for (uint32_t k = 0;; k += 3) {
		const std::array<fix, 3> p{ draw(own, from + k, -ONE, ONE), draw(own, from + k + 1, -ONE, ONE), draw(own, from + k + 2, -ONE, ONE) };
		const fix r = mul(p[0], p[0]) + mul(p[1], p[1]) + mul(p[2], p[2]);
		if (r > R(1) && r <= ONE)
			return unit(p);
	}
}

std::array<fix, 3> unit(std::array<fix, 3> p)
{
	const fix length = std::max<fix>(1, terragen::sqrt(mul(p[0], p[0]) + mul(p[1], p[1]) + mul(p[2], p[2])));
	for (fix &c : p)
		c = div(c, length);
	return p;
}

} // namespace

namespace {


// A lineage's preset past the first of each, by weight (SMALL, TALL, COVER)
int presetFor(uint32_t own)
{
	const auto &rows = preset::rows();
	const auto weight = [&](const preset::Row &row) {
		return row.cover.on ? COVER : row.sward ? SWARD : rangeHi(row, Gene::Height) < SMALL_BELOW ? SMALL : TALL;
	};
	uint32_t total = 0;
	for (const preset::Row &row : rows)
		total += weight(row);
	uint32_t at = mix(own, 77) % total;
	for (int i = 0; i < (int)rows.size(); i++) {
		if (at < weight(rows[i]))
			return i;
		at -= weight(rows[i]);
	}
	return (int)rows.size() - 1;
}

// Another preset of its group it's blended toward (−1: none, unblended); never a cover, nor toward one
int partnerOf(int which, uint32_t own)
{
	const auto &rows = preset::rows();
	if (rows[which].cover.on || draw(own, 9000, 0, ONE) >= BLENDS)
		return -1;
	std::vector<int> group;
	for (int i = 0; i < (int)rows.size(); i++)
		if (i != which && !rows[i].cover.on && std::string(rows[i].preset.group) == rows[which].preset.group)
			group.push_back(i);
	return group.empty() ? -1 : group[mix(own, 9002) % group.size()];
}

// The top of a preset's range for a gene (its usual where it says nothing)
fix rangeHi(const preset::Row &row, Gene gene)
{
	for (const preset::Range &r : row.genes)
		if (r.gene == gene)
			return r.hi;
	return GENES[(int)gene].usual;
}

std::string nameOf(uint32_t world, uint32_t own)
{
	// (a world keeps eight onsets, three vowels and three codas of them)
	std::string out;
	const uint32_t syllables = 2 + mix(own, 90) % 2;
	for (uint32_t i = 0; i < syllables; i++) {
		out += ONSETS[mix(world, 100 + mix(own, i * 3) % 8) % countOf(ONSETS)];
		out += VOWELS[mix(world, 200 + mix(own, i * 3 + 1) % 3) % countOf(VOWELS)];
		if (i + 1 == syllables)
			out += CODAS[mix(world, 300 + mix(own, i * 3 + 2) % 3) % countOf(CODAS)];
	}
	out[0] = (char)(out[0] - 'a' + 'A');
	return out;
}

} // namespace

} // namespace flora
