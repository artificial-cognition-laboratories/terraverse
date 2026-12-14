// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/world/generate/place/terra_sward.h"
#include "src/server/world/generate/place/terra_standing.h"
#include <algorithm>

namespace terra {

namespace {

using terragen::fix;
using terragen::ONE;
using terragen::ratio;
using Layer = flora::Forest::Layer;

constexpr fix R(int64_t hundredths) { return ratio(hundredths, 100); }
// 0 below lo, 1 above hi, a straight ramp between
fix ramp(fix v, fix lo, fix hi) { return terragen::clamp(terragen::div(v - lo, hi - lo), 0, ONE); }

fix thickness(const flora::Lineage &l, const flora::Traits &t, const flora::Site &site, const terragen::Cover &cover,
		const terra::Column &c);

// how thick a sward stands, of its thickest: where it barely grows, this much; past its least light by LIGHT_ENOUGH,
// it's had all the light it wants; stones and steep ground thin it (STONY, STEEP_FROM..STEEP_TO, to STEEP_THINS)
const fix SPARSE = R(25), LIGHT_ENOUGH = R(35), STONY = R(60);
const fix STEEP_FROM = ONE, STEEP_TO = 2 * ONE, STEEP_THINS = R(70);
// one node's from the next: a field's grain, so it's never one even carpet
const fix PATCHY = R(35);

} // namespace

std::optional<Grass> sward(const flora::Forest &forest, const terra::Column &c, const terragen::Cover &cover, int32_t x, int32_t z)
{
	const flora::Site site = siteOf(c, cover, Layer::Sward);
	const terragen::Dir d = c.at.dir();
	const flora::Forest::Spot spot{ { d.x, d.y, d.z }, x, z, cover.roll };
	const int lineage = forest.choose(Layer::Sward, site, spot);
	if (lineage < 0)
		return std::nullopt;
	const flora::Lineage &l = forest.all()[(size_t)lineage];
	// (choose works from the site rounded: the column's own may not bear it, at the edge of what it bears)
	const flora::Traits t = flora::traits(l, site);
	if (!t.lives)
		return std::nullopt;
	const fix thick = thickness(l, t, site, cover, c);
	const int density = std::clamp(terragen::roundInt(thick * 255), 0, 255);
	if (density == 0)
		return std::nullopt;
	const int height = std::clamp(terragen::roundInt(t.gene(flora::Gene::Height) * 16), 1, 255);
	return Grass{ flora::Forest::idOf(lineage, site, cover.roll), lineage, (uint8_t)height, (uint8_t)density };
}

namespace {

fix thickness(const flora::Lineage &l, const flora::Traits &t, const flora::Site &site, const terragen::Cover &cover,
		const terra::Column &c)
{
	using terragen::lerp;
	using terragen::mul;
	// how near its full height it grows here: what the site gives it
	const fix fit = terragen::div(t.gene(flora::Gene::Height), std::max<fix>(1, l.genes[(int)flora::Gene::Height]));
	fix thick = lerp(SPARSE, ONE, std::clamp<fix>(fit, 0, ONE));
	thick = mul(thick, ramp(site.light, l.shade, std::min(ONE, l.shade + LIGHT_ENOUGH)));
	thick = mul(thick, ONE - mul(STONY, std::clamp<fix>(c.made_of.stones, 0, ONE)));
	thick = mul(thick, ONE - mul(STEEP_THINS, ramp(cover.slope, STEEP_FROM, STEEP_TO)));
	const fix grain = (fix)((cover.roll >> 4) & 0xffff); // (0..1, its own bits: choose's draw is hashed from all of them)
	return mul(thick, ONE - mul(PATCHY, grain));
}

} // namespace

} // namespace terra
