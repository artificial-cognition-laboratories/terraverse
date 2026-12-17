// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/site/site.h"
#include "library/universe/worlds/gen/flora/floragen/src/common/colour.h"
#include "library/universe/worlds/gen/flora/floragen/src/common/maths.h"

namespace flora {

const char *const KIND_NAMES[(int)Kind::Count] = { "competitor", "tolerator", "pioneer" };
const char *const LIMIT_NAMES[(int)Limit::Count] = { "none", "cold", "drought", "hunger", "rooting", "shade", "wet" };

namespace {

const fix MOST_SLOPE = toFix(2); // steeper ground stands its plants no further over than this

// Growth stops where the year's too cold; past mild, more heat adds nothing.
const fix COLD_FROM = R(-80), COLD_TO = R(50);
// What rain leaves a plant, 0..1 of soaked, to how well watered it is.
const fix DRY_FROM = R(5), DRY_TO = R(55);
const fix SAND_DRAINS = R(45), CLAY_HOLDS = R(10), STONES_DRAIN = R(30); // of the water, by their share of the soil
const fix HEAT_DRIES = R(15);  // of soaked, at the hottest
const fix SUMMER_DROUGHT = R(12); // the same, where all the rain is winter's and the summer's hot
const fix BANK_WATER = R(85);  // a bank's roots reach the river
const int32_t SOIL_HOLDS = 4, SOIL_ROOTS = 3; // blocks: soil deeper than this holds no more water, cramps no more roots
const fix THIN_ROOTING = R(40); // on bare rock
const fix POOR_FOOD = R(60);    // on the poorest ground
const fix WIND_UPSETS = R(80);
const fix STEEP_FROM = R(50), STEEP_TO = R(150); // rise over run: ground that slides
const fix PIONEERS = R(60), COMPETITORS = R(45);

const fix STORED = R(65);          // the water a plant that stores it always has
const fix SHADED = R(70);          // growth at the least light a lineage bears, of its growth in all it can use
const fix LIGHT_ENOUGH = R(50);
const fix EDGE = R(12), STUNTED = R(45); // at the edge of what it bears, it's this short
const fix SEEDLING = R(12);
const int32_t ROCK_HOLDS = 6, DEPTH_HOLDS = 7; // roots hold a tree this tall on bare rock, and this much more per block of soil
const fix WIND_STUNTS = R(45);
const fix FINE_UNDER = R(250), QUARTER_UNDER = toFix(10); // a plant that spans less than this grows in sixteenths, then quarters, then halves
const fix SHADE_GROWS = R(60), DRY_SHRINKS = R(55); // a leaf's length: in deep shade, and in drought
const fix SHADE_WIDENS = R(30), DRY_NARROWS = R(30);
const fix FEWER = R(55);           // leaves at a node, where it barely grows
const fix FLAT = R(70), SHADE_CLEARS = R(55); // fire country's push toward a flat crown, and shade's bare trunk
const fix COLD_CONES = R(50);
const fix SHADE_LEVEL = R(40);     // leaves turn level to catch the light
const fix WINTER = R(75), DRY_SEASON = R(45);
const fix BARE = R(10), LEAFED = R(22), TURNING = R(30), BLOOM_FROM = R(14), BLOOM_TO = R(30), SPRING = R(25);
const uint32_t DRY_LEAF = 0x9a9c72, COLD_LEAF = 0x2f4a3a, LUSH_LEAF = 0x2f8a2a, STRAW = 0xc8b878;
const fix PATCH_SMALL = R(70), PATCH_LARGE = R(220);

fix after(fix from, fix to) { return (to - from) & (ONE - 1); }

} // namespace

Strategy strategy(const Site &s)
{
	Strategy out{};
	out.warmth = ramp(s.heat, COLD_FROM, COLD_TO);

	// water: the rain, what the soil keeps of it, less what the heat takes back
	const fix hot = maxx(0, s.heat);
	const fix holds = clamp(ONE - mul(SAND_DRAINS, s.sand) + mul(CLAY_HOLDS, s.clay) - mul(STONES_DRAIN, s.stones), R(20), ONE);
	const fix deep = lerp(HALF, ONE, ramp(toFix(s.depth), 0, toFix(SOIL_HOLDS)));
	fix left = mul(mul((s.wet + ONE) / 2, holds), deep) - mul(HEAT_DRIES, hot);
	left -= mul(mul(SUMMER_DROUGHT, maxx(0, -s.season)), hot);
	out.water = ramp(left, DRY_FROM, DRY_TO);
	if (s.bank)
		out.water = maxx(out.water, BANK_WATER);

	out.light = clamp(s.light, 0, ONE);
	out.food = lerp(POOR_FOOD, ONE, clamp(s.fertility, 0, ONE));
	out.rooting = lerp(THIN_ROOTING, ONE, ramp(toFix(s.depth), 0, toFix(SOIL_ROOTS)));
	// the climate's shorter supply sets the pace (Liebig's law); the ground scales it
	out.vigour = mul(std::min(out.warmth, out.water), mul(out.food, out.rooting));
	out.disturbance = std::max({ mul(WIND_UPSETS, clamp(s.wind, 0, ONE)), ramp(s.slope, STEEP_FROM, STEEP_TO), clamp(s.upset, 0, ONE) });

	out.kind = out.disturbance > PIONEERS ? Kind::Pioneer : out.vigour > COMPETITORS ? Kind::Competitor : Kind::Tolerator;
	// the shortest supply (food and rooting never fall to nothing: a tie goes to the climate)
	out.limit = Limit::None;
	fix least = R(90);
	const std::pair<fix, Limit> needs[] = { { out.warmth, Limit::Cold }, { out.water, Limit::Drought },
		{ out.food, Limit::Hunger }, { out.rooting, Limit::Rooting } };
	for (const auto &[met, limit] : needs)
		if (met < least) {
			least = met;
			out.limit = limit;
		}
	return out;
}

Traits traits(const Lineage &l, const Site &site, const Life &life)
{
	const Strategy s = strategy(site);
	Traits t{};
	t.genes = l.genes;
	t.cover = l.cover;
	t.why = Limit::None;
	if (s.warmth < l.cold)
		t.why = Limit::Cold;
	else if (s.water < l.dry)
		t.why = Limit::Drought;
	else if (s.water > l.sodden)
		t.why = Limit::Wet;
	else if (l.wet_feet && !site.bank)
		t.why = Limit::Drought; // (its roots want standing water, whatever the rain)
	else if (s.light < l.shade)
		t.why = Limit::Shade;
	t.lives = t.why == Limit::None;
	const auto gene = [&](Gene g) -> fix & { return t.genes[(int)g]; };

	const fix water = l.stores ? maxx(s.water, STORED) : s.water;
	const fix lit = ramp(s.light, l.shade, std::min(ONE, l.shade + LIGHT_ENOUGH)), dim = ONE - lit;
	const fix vigour = mul(std::min({ s.warmth, water, lerp(SHADED, ONE, lit) }), mul(s.food, s.rooting));
	const fix margin = std::min(ramp(s.warmth, l.cold, l.cold + EDGE), l.stores ? ONE : ramp(s.water, l.dry, l.dry + EDGE));
	const fix wind = clamp(site.wind, 0, ONE), hot = maxx(0, site.heat);
	const fix age = clamp(life.age, 0, ONE), young = ONE - age, grown = ONE - mul(young, young);
	const bool woody = gene(Gene::Woody) >= HALF;
	t.age = age;
	t.lean = wind;
	t.slope = clamp(site.slope, 0, MOST_SLOPE);

	// height: what the site grows, what roots hold, what wind and the edge leave, and how far it's got
	fix tall = mul(gene(Gene::Height), lerp(gene(Gene::Low), ONE, vigour));
	if (woody)
		tall = std::min(tall, toFix(ROCK_HOLDS + DEPTH_HOLDS * site.depth));
	tall = mul(mul(mul(tall, ONE - mul(WIND_STUNTS, wind)), lerp(STUNTED, ONE, margin)), lerp(SEEDLING, ONE, grown));
	gene(Gene::Height) = maxx(tall, R(3));

	// leaves: bigger and wider in shade, smaller and narrower in drought, fewer where it barely grows, level to catch what light there is
	gene(Gene::Size) = mul(mul(gene(Gene::Size), ONE + mul(dim, SHADE_GROWS)), lerp(DRY_SHRINKS, ONE, water));
	gene(Gene::Width) = mul(mul(gene(Gene::Width), ONE + mul(dim, SHADE_WIDENS)), lerp(ONE - DRY_NARROWS, ONE, water));
	for (const Gene g : { Gene::Leaves, Gene::Terminal })
		if (gene(g) > 0)
			gene(g) = toFix(std::max(1, roundInt(mul(gene(g), lerp(FEWER, ONE, vigour)))));
	gene(Gene::Spread) = lerp(gene(Gene::Spread), HALF_PI, mul(dim, SHADE_LEVEL));
	if (water < R(30) && !l.stores)
		gene(Gene::Thick) = std::min(gene(Gene::Thick) + ONE, toFix(4));
	// crowns: fire country (heat and a dry season) and drought flatten and lift them; cold makes cones; shade lifts them
	if (woody) {
		const fix flat = mul(FLAT, maxx(mul(hot, fabsx(site.season)), mul(ONE - water, HALF)));
		gene(Gene::Crown) = clamp(gene(Gene::Crown) + mul(flat, ONE - gene(Gene::Crown)) - mul(COLD_CONES, ONE - s.warmth), -ONE, ONE);
		gene(Gene::Bare) = std::max({ gene(Gene::Bare), mul(dim, SHADE_CLEARS), mul(flat, R(40)) });
	}
	// crooked: thin soil, wind, the edge of its range, great age
	const fix thin_soil = div(ONE - s.rooting, ONE - THIN_ROOTING);
	gene(Gene::Wander) = clamp(gene(Gene::Wander) + std::max({ mul(thin_soil, R(40)), mul(wind, R(40)), mul(ONE - margin, R(50)), age > R(80) ? (age - R(80)) * 2 : 0 }), 0, ONE);
	// the young haven't branched as far
	gene(Gene::Levels) = toFix(roundInt(mul(gene(Gene::Levels), grown)));

	// the grain: what it spans
	const fix span = std::max(gene(Gene::Height), mul(gene(Gene::Size), ONE + gene(Gene::Stalk)) + gene(Gene::Raised));
	t.grain = l.cover.on || span < FINE_UNDER ? 16 : span < QUARTER_UNDER ? 4 : 2;

	// the year
	const bool winters = s.warmth < WINTER, dries = fabsx(site.season) > DRY_SEASON && s.water < HALF;
	t.evergreen = l.evergreen || l.stores || !(winters || dries);
	const fix dead = !winters && dries && site.season < 0 ? HALF : 0;
	const fix since = after(dead, life.season), until = after(life.season, dead);
	fix turned = 0;
	t.leafing = ONE;
	if (!t.evergreen) {
		t.leafing = ramp(std::min(since, until), BARE, LEAFED);
		turned = until < TURNING ? ONE - ramp(until, BARE, TURNING) : 0;
		t.flowering = since > BLOOM_FROM && since < BLOOM_TO ? ONE : 0;
	} else {
		const fix from_spring = std::min(after(SPRING, life.season), after(life.season, SPRING));
		t.flowering = from_spring < (BLOOM_TO - BLOOM_FROM) / 2 ? ONE : 0;
	}
	if (age < R(25))
		t.flowering = 0;

	t.colours = l.colours;
	uint32_t leaf = colour::blend(l.colours.leaf, DRY_LEAF, mul(R(60), ONE - water));
	leaf = colour::blend(leaf, COLD_LEAF, mul(R(45), ONE - s.warmth));
	leaf = colour::blend(leaf, LUSH_LEAF, mul(R(30), mul(s.warmth, s.water)));
	if (woody)
		leaf = colour::blend(leaf, l.colours.autumn, mul(turned, R(90)));
	else if (!t.evergreen) {
		leaf = colour::blend(leaf, STRAW, mul(ONE - t.leafing, R(85))); // (what isn't woody dies back to straw, and stands)
		t.leafing = ONE;
	}
	t.colours.leaf = leaf;
	t.colours.vein = colour::blend(l.colours.vein, leaf, R(30));
	t.patch = lerp(PATCH_SMALL, PATCH_LARGE, vigour);
	if (l.cover.on)
		t.cover.flowers = t.flowering > 0 ? gene(Gene::Bloom) : 0;
	return t;
}

} // namespace flora
