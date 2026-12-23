// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/terragen/src/land/under/bands.h"
#include "library/universe/worlds/gen/terra/terragen/src/world.h"
#include <algorithm>
#include <stdexcept>
#include <string_view>

// What a soil is made from and how it's named (split from soil.cpp, sprint 194): each rock's minerals as they
// weather, the four parent classes and stoniness the blocks are named by, and the points of fine earth a
// block's param2 holds. How the ground comes to be each is soil.cpp.
namespace terragen {

namespace {

using namespace soilbands;


const fix ORGANIC_LEVELS[SOIL_ORGANIC] = { 0, ratio(8, 100), ratio(40, 100) }; // mineral, ordinary topsoil, peat

const int32_t TRIANGLE = 66; // sand and clay in tenths with sand + clay ≤ 10

int32_t triangle(int32_t sand, int32_t clay)
{
	return sand * 11 - sand * (sand - 1) / 2 + clay;
}

// Goldich's order (substances.json `weathers`): rate, and kg kept a kg
// (half a mole of kaolinite a mole of feldspar, by their molar masses)
const fix OLIVINE = ONE, PYROXENE = ratio(60, 100), PLAGIOCLASE = ratio(40, 100), FELDSPAR = ratio(15, 100),
		MICA = ratio(8, 100), CALCITE = ONE, LASTS = 0;
const fix KEEP_PLAGIOCLASE = ratio(492, 1000), KEEP_FELDSPAR = ratio(464, 1000), KEEP_MICA = ratio(972, 1000);

#define MINERAL(id, share, rate, keep) ParentMineral{ id, ratio(share, 100), rate, keep, -1 }
#define QUARTZ(share) MINERAL("silica", share, LASTS, 0)
#define K_FELDSPAR(share) MINERAL("feldspar", share, FELDSPAR, KEEP_FELDSPAR)
#define NA_FELDSPAR(share) MINERAL("plagioclase", share, PLAGIOCLASE, KEEP_PLAGIOCLASE)
#define MICAS(share) MINERAL("mica", share, MICA, KEEP_MICA)
#define PYROXENES(share) MINERAL("pyroxene", share, PYROXENE, 0)
#define OLIVINES(share) MINERAL("olivine", share, OLIVINE, 0)
#define CALCITES(share) MINERAL("calcite", share, CALCITE, 0)
#define KAOLINITE(share) ParentMineral{ "kaolinite", ratio(share, 100), LASTS, 0, CLAY }
const ParentRock PARENTS[(int)Rock::Count] = {
	{ { QUARTZ(30), K_FELDSPAR(55), MICAS(15) }, SAND, ONE },                    // granite
	{ { K_FELDSPAR(50), QUARTZ(30), MICAS(20) }, SAND, ratio(8, 10) },           // gneiss
	{ { MICAS(50), QUARTZ(30), KAOLINITE(20) }, SILT, ratio(7, 10) },            // slate
	{ { PYROXENES(45), NA_FELDSPAR(45), OLIVINES(10) }, SAND, ratio(7, 10) },    // basalt
	{ { NA_FELDSPAR(60), PYROXENES(30), QUARTZ(10) }, SAND, ratio(8, 10) },      // andesite
	{ { QUARTZ(60), K_FELDSPAR(30), NA_FELDSPAR(10) }, SILT, toFix(3) },         // tuff
	{ { QUARTZ(73), K_FELDSPAR(24), MINERAL("magnetite", 3, ratio(20, 1000), ratio(1035, 1000)) }, SAND, HALF }, // obsidian (its iron what makes it black)
	{ { QUARTZ(90), K_FELDSPAR(10) }, SAND, toFix(3) },                          // sandstone
	{ { KAOLINITE(60), QUARTZ(30), CALCITES(10) }, SILT, toFix(4) },             // shale
	{ { CALCITES(90), KAOLINITE(6), QUARTZ(4) }, SILT, ONE },                    // limestone
	{ { NA_FELDSPAR(90), PYROXENES(10) }, SAND, ONE },                           // anorthosite
	{ { NA_FELDSPAR(60), PYROXENES(25), OLIVINES(10), QUARTZ(5) }, GRAVEL, toFix(2) }, // breccia
	{ {}, STONE, ONE },                                                          // ice: nothing to weather
	// (sprint 192) generated from blends.json and each mineral's weathering in substances.json (held to them by
	// test_terragen_matter)
	{ { ParentMineral{ "plagioclase", ratio(60, 100), ratio(400, 1000), ratio(492, 1000), -1 }, ParentMineral{ "hornblende", ratio(30, 100), ratio(500, 1000), 0, -1 }, ParentMineral{ "biotite", ratio(10, 100), ratio(300, 1000), ratio(288, 1000), -1 } }, GRAVEL, ratio(900, 1000) }, // diorite
	{ { ParentMineral{ "plagioclase", ratio(50, 100), ratio(400, 1000), ratio(492, 1000), -1 }, ParentMineral{ "pyroxene", ratio(40, 100), ratio(600, 1000), 0, -1 }, ParentMineral{ "olivine", ratio(10, 100), ONE, 0, -1 } }, GRAVEL, ratio(800, 1000) }, // gabbro
	{ { ParentMineral{ "olivine", ratio(70, 100), ONE, 0, -1 }, ParentMineral{ "pyroxene", ratio(25, 100), ratio(600, 1000), 0, -1 }, ParentMineral{ "chromite", ratio(5, 100), 0, 0, -1 } }, GRAVEL, ONE }, // peridotite
	{ { ParentMineral{ "silica", ratio(40, 100), 0, 0, -1 }, ParentMineral{ "feldspar", ratio(50, 100), ratio(150, 1000), ratio(464, 1000), -1 }, ParentMineral{ "biotite", ratio(10, 100), ratio(300, 1000), ratio(288, 1000), -1 } }, SAND, ratio(800, 1000) }, // rhyolite
	{ { ParentMineral{ "mica", ratio(45, 100), ratio(80, 1000), ratio(972, 1000), -1 }, ParentMineral{ "silica", ratio(35, 100), 0, 0, -1 }, ParentMineral{ "biotite", ratio(10, 100), ratio(300, 1000), ratio(288, 1000), -1 }, ParentMineral{ "chlorite", ratio(10, 100), ratio(200, 1000), ratio(464, 1000), -1 } }, SAND, ratio(1200, 1000) }, // schist
	{ { ParentMineral{ "mica", ratio(50, 100), ratio(80, 1000), ratio(972, 1000), -1 }, ParentMineral{ "chlorite", ratio(20, 100), ratio(200, 1000), ratio(464, 1000), -1 }, ParentMineral{ "silica", ratio(30, 100), 0, 0, -1 } }, SAND, ratio(1300, 1000) }, // phyllite
	{ { ParentMineral{ "serpentine", ratio(90, 100), ratio(600, 1000), 0, -1 }, ParentMineral{ "magnetite", ratio(5, 100), ratio(20, 1000), ratio(1035, 1000), -1 }, ParentMineral{ "chromite", ratio(5, 100), 0, 0, -1 } }, SAND, ratio(1100, 1000) }, // serpentinite
	{ { ParentMineral{ "calcite", ratio(97, 100), ONE, 0, -1 }, ParentMineral{ "silica", ratio(3, 100), 0, 0, -1 } }, GRAVEL, ratio(900, 1000) }, // marble
	{ { ParentMineral{ "silica", ratio(95, 100), 0, 0, -1 }, ParentMineral{ "feldspar", ratio(5, 100), ratio(150, 1000), ratio(464, 1000), -1 } }, SAND, ratio(500, 1000) }, // quartzite
	{ { ParentMineral{ "silica", ratio(60, 100), 0, 0, -1 }, ParentMineral{ "illite", ratio(30, 100), 0, 0, CLAY }, ParentMineral{ "feldspar", ratio(10, 100), ratio(150, 1000), ratio(464, 1000), -1 } }, SILT, ratio(1300, 1000) }, // siltstone
	{ { ParentMineral{ "illite", ratio(50, 100), 0, 0, CLAY }, ParentMineral{ "kaolinite", ratio(20, 100), 0, 0, CLAY }, ParentMineral{ "silica", ratio(30, 100), 0, 0, -1 } }, SILT, ratio(2500, 1000) }, // mudstone
	{ { ParentMineral{ "calcite", ratio(97, 100), ONE, 0, -1 }, ParentMineral{ "silica", ratio(3, 100), 0, 0, -1 } }, SILT, ratio(2000, 1000) }, // chalk
	{ { ParentMineral{ "silica", ratio(60, 100), 0, 0, -1 }, ParentMineral{ "feldspar", ratio(20, 100), ratio(150, 1000), ratio(464, 1000), -1 }, ParentMineral{ "calcite", ratio(20, 100), ONE, 0, -1 } }, GRAVEL, ratio(1200, 1000) }, // conglomerate
	{ { ParentMineral{ "dolomite", ratio(90, 100), ratio(800, 1000), 0, -1 }, ParentMineral{ "calcite", ratio(7, 100), ONE, 0, -1 }, ParentMineral{ "kaolinite", ratio(3, 100), 0, 0, CLAY } }, SAND, ratio(900, 1000) }, // dolostone
};

} // namespace

const char *const SOIL_STONY_NAMES[SOIL_STONY] = { "", "stony", "gravelly", "gravel" };

Rock soilRock(Rock rock)
{
	for (const ParentMineral &m : PARENTS[(int)rock].minerals)
		if (m.id)
			return rock;
	return Rock::Granite;
}

const fix SOIL_EXTENT = ratio(35, 10);

SoilMinerals soilMinerals(Rock rock)
{
	SoilMinerals out;
	fix grains = 0, clay = 0;
	const auto add = [](std::vector<SoilMinerals::Part> &to, const char *id, fix share) {
		for (SoilMinerals::Part &p : to)
			if (std::string_view(p.id) == id) {
				p.share += share;
				return;
			}
		to.push_back({ id, share });
	};
	for (const ParentMineral &m : PARENTS[(int)soilRock(rock)].minerals) {
		if (!m.id)
			continue;
		const fix left = m.rate > 0 ? mul(m.share, exp(-mul(SOIL_EXTENT, m.rate))) : m.share;
		if (m.finest == CLAY) {
			add(out.clay, m.id, left);
			clay += left;
		} else if (left > 0) {
			add(out.grains, m.id, left);
			grains += left;
		}
		const fix kept = mul(m.share - left, m.keep);
		if (kept > 0) {
			add(out.clay, "kaolinite", kept);
			clay += kept;
		}
	}
	for (SoilMinerals::Part &p : out.grains)
		p.share = div(p.share, grains);
	for (SoilMinerals::Part &p : out.clay)
		p.share = div(p.share, clay);
	// a rock that leaves no clay of its own (a limestone dissolves) still has its fines' clay blown and washed in
	if (out.clay.empty())
		out.clay.push_back({ "kaolinite", ONE });
	return out;
}

int soilStony(fix stones)
{
	return stones < ratio(15, 100) ? 0 : stones < ratio(35, 100) ? 1 : stones < ratio(60, 100) ? 2 : 3;
}

fix soilStonesOf(int stony)
{
	static const fix SHARE[SOIL_STONY] = { ratio(5, 100), ratio(25, 100), ratio(47, 100), ratio(75, 100) };
	if (stony < 0 || stony >= SOIL_STONY)
		throw std::invalid_argument("no stony class " + std::to_string(stony));
	return SHARE[stony];
}

const ParentRock &parentRock(Rock rock)
{
	return PARENTS[(int)rock];
}

uint8_t soilIndex(const Soil &s)
{
	fix mineral = s.sand + s.silt + s.clay;
	if (mineral <= 0)
		mineral = ONE;
	int32_t sand = std::clamp(roundInt(div(s.sand, mineral) * 10), 0, 10);
	int32_t clay = std::clamp(roundInt(div(s.clay, mineral) * 10), 0, 10 - sand);
	int32_t level = 0;
	for (int32_t k = 1; k < SOIL_ORGANIC; k++)
		if (fabsx(s.organic - ORGANIC_LEVELS[k]) < fabsx(s.organic - ORGANIC_LEVELS[level]))
			level = k;
	return (uint8_t)(level * TRIANGLE + triangle(sand, clay));
}

Soil soilPoint(uint8_t index)
{
	if (index >= SOIL_POINTS)
		throw std::invalid_argument("no soil point " + std::to_string(index));
	int32_t level = index / TRIANGLE, rest = index % TRIANGLE, sand = 0;
	while (triangle(sand + 1, 0) <= rest)
		sand++;
	int32_t clay = rest - triangle(sand, 0);
	return { ratio(sand, 10), ratio(10 - sand - clay, 10), ratio(clay, 10), ORGANIC_LEVELS[level] };
}

} // namespace terragen
