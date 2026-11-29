// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/life/flora/genes/presets.h"
#include "library/life/flora/common/colour.h"

namespace flora {

namespace {

std::string nameOf(uint32_t world, uint32_t own);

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
	const int presets = (int)preset::rows().size();
	for (int i = 0; i < count; i++) {
		const uint32_t own = mix(seed, 0x464c4f52u + (uint32_t)i); // "FLOR"
		const int which = i < presets ? i : (int)(mix(own, 77) % (uint32_t)presets);
		const preset::Row &row = preset::rows()[which];
		Lineage l{};
		l.seed = own;
		l.name = nameOf(seed, own);
		l.preset = which;
		l.cover = row.cover;
		l.sodden = row.sodden;
		l.stores = row.stores;
		l.evergreen = row.evergreen;
		uint32_t n = 0;
		const auto in = [&](fix lo, fix hi) { return draw(own, n++, lo, hi); };
		const auto roll = [&]() { return mix(own, 1000 + n++); };
		const auto among = [&](const uint32_t *palette, uint32_t size) {
			const uint32_t one = palette[roll() % size], other = palette[roll() % size];
			return colour::blend(one, other, in(0, ONE));
		};
		for (int g = 0; g < (int)Gene::Count; g++)
			l.genes[g] = GENES[g].usual;
		for (const preset::Range &r : row.genes)
			l.genes[(int)r.gene] = in(r.lo, r.hi);
		// the odd one: a gene pushed past its kind's range
		if (roll() % STRAYS == 0) {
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
		if (row.cover.on)
			l.cover.tufted = row.cover.tufted;
		l.colours.bark = among(BARKS, countOf(BARKS));
		l.colours.leaf = colour::blend(row.leaf[0], row.leaf[1], in(0, ONE));
		if (roll() % ODD_LEAF == 0)
			l.colours.leaf = colour::blend(l.colours.leaf, ODD_LEAVES[roll() % countOf(ODD_LEAVES)], R(65));
		l.colours.vein = colour::blend(l.colours.leaf, VEINS[roll() % countOf(VEINS)], in(R(45), R(85)));
		l.colours.bloom = BLOOMS[roll() % countOf(BLOOMS)];
		l.colours.autumn = among(AUTUMNS, countOf(AUTUMNS));
		out.push_back(l);
	}
	return out;
}

namespace {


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
