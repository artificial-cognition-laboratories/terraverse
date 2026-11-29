// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/world/generate/place/terra_standing.h"
#include <algorithm>

namespace terra {

namespace {

using terragen::fix;
using terragen::ONE;

const fix CANOPY_SHADES = 85 * ONE / 100; // the light a closed canopy takes

std::optional<Standing> chosen(const flora::Forest &forest, const terra::Column &c, const terragen::Cover &cover, int32_t x, int32_t z, bool tree);

} // namespace

flora::Site siteOf(const terra::Column &c, const terragen::Cover &cover, bool under)
{
	const terragen::Column &g = c.ground.column;
	flora::Site site;
	site.heat = g.heat;
	site.wet = g.wet;
	site.season = g.season;
	site.fertility = cover.fertility;
	site.sand = c.made_of.sand;
	site.clay = c.made_of.clay;
	site.stones = c.made_of.stones;
	site.depth = std::clamp<s32>(c.soil, 0, 8);
	site.slope = cover.slope;
	site.bank = cover.bank;
	if (under)
		site.light = ONE - terragen::mul(cover.density, CANOPY_SHADES);
	return site;
}

std::optional<Standing> standing(const flora::Forest &forest, const terra::Column &c, const terragen::Cover &cover, int32_t x, int32_t z)
{
	if (!cover.tree && ((cover.roll >> 16) & 0xffff) >= (uint32_t)terragen::mul(cover.density, GROUND_PLANTS))
		return std::nullopt;
	return chosen(forest, c, cover, x, z, cover.tree);
}

std::optional<Standing> treeAt(const flora::Forest &forest, const terra::Column &c, const terragen::Cover &cover, int32_t x, int32_t z)
{
	return chosen(forest, c, cover, x, z, true);
}

namespace {

std::optional<Standing> chosen(const flora::Forest &forest, const terra::Column &c, const terragen::Cover &cover, int32_t x, int32_t z, bool tree)
{
	const flora::Site site = siteOf(c, cover, !tree);
	const int lineage = forest.choose(tree ? flora::Forest::Layer::Trees : flora::Forest::Layer::Ground, site, x, z, cover.roll);
	if (lineage < 0)
		return std::nullopt;
	return Standing{ flora::Forest::idOf(lineage, site, cover.roll), lineage, tree, (int)((cover.roll >> 8) % 4), ((cover.roll >> 10) & 1) != 0,
		cover.slope >= SLOPED };
}

} // namespace

} // namespace terra
