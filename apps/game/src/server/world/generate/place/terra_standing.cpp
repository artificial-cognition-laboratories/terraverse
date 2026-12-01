// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/world/generate/place/terra_standing.h"
#include <algorithm>

namespace terra {

namespace {

using terragen::fix;
using terragen::ONE;
using Layer = flora::Forest::Layer;

// the light a layer's left by the cover over it, at the most (a closed wood: density 1), by layer (sprint 140): the
// canopy in the sun, the trees under it in part shade, shrubs and herbs in the deepest
const fix SHADED[(int)Layer::Count] = { 0, 50 * ONE / 100, 85 * ONE / 100, 95 * ONE / 100 };
// of tree spots, the share the trees under the canopy take; of the ground's plants, the shrubs'
const uint32_t UNDER_OF = 5, UNDER = 2, SHRUBS_OF = 20, SHRUBS = 7;

std::optional<Standing> chosen(const flora::Forest &forest, const terra::Column &c, const terragen::Cover &cover, int32_t x, int32_t z,
		Layer layer);
Layer treeLayer(uint32_t roll);
Layer groundLayer(uint32_t roll);

} // namespace

flora::Site siteOf(const terra::Column &c, const terragen::Cover &cover, Layer layer)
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
	site.light = ONE - terragen::mul(cover.density, SHADED[(int)layer]);
	return site;
}

std::optional<Standing> standing(const flora::Forest &forest, const terra::Column &c, const terragen::Cover &cover, int32_t x, int32_t z)
{
	if (cover.tree)
		return chosen(forest, c, cover, x, z, treeLayer(cover.roll));
	if (((cover.roll >> 16) & 0xffff) >= (uint32_t)terragen::mul(cover.density, GROUND_PLANTS))
		return std::nullopt;
	return chosen(forest, c, cover, x, z, groundLayer(cover.roll));
}

std::optional<Standing> treeAt(const flora::Forest &forest, const terra::Column &c, const terragen::Cover &cover, int32_t x, int32_t z)
{
	return chosen(forest, c, cover, x, z, treeLayer(cover.roll));
}

namespace {

// A plant of that layer, or where none lives, of the layer beside it (the canopy and the trees under it; shrubs and
// herbs): a tree spot where nothing tall lives still has its small tree
std::optional<Standing> chosen(const flora::Forest &forest, const terra::Column &c, const terragen::Cover &cover, int32_t x, int32_t z,
		Layer layer)
{
	const terragen::Dir d = c.at.dir();
	const flora::Forest::Spot spot{ { d.x, d.y, d.z }, x, z, cover.roll };
	for (const Layer l : { layer, (Layer)((int)layer ^ 1) }) {
		const flora::Site site = siteOf(c, cover, l);
		const int lineage = forest.choose(l, site, spot);
		if (lineage < 0)
			continue;
		const bool tree = l == Layer::Canopy || l == Layer::Understory;
		return Standing{ flora::Forest::idOf(lineage, site, cover.roll), lineage, l, tree, (int)((cover.roll >> 8) % 4),
			((cover.roll >> 10) & 1) != 0, cover.slope >= SLOPED };
	}
	return std::nullopt;
}

Layer treeLayer(uint32_t roll)
{
	return (roll >> 20) % UNDER_OF < UNDER ? Layer::Understory : Layer::Canopy;
}

Layer groundLayer(uint32_t roll)
{
	return (roll >> 24) % SHRUBS_OF < SHRUBS ? Layer::Shrub : Layer::Herb;
}

} // namespace

} // namespace terra
