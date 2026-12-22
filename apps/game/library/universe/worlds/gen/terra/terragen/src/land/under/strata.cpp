// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/terragen/src/planet/shape/geology.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/stages.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/grid/grid.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/grid/plates.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/grid/setting.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/noise.h"
#include "library/universe/worlds/gen/terra/terragen/src/world.h"
#include <algorithm>
#include <array>
#include <queue>

namespace terragen {

using namespace plates;

// ---- a column's geology ---------------------------------------------------

namespace {

// a hash of a block, for scattered things (sulfur crystals)
uint32_t blockHash(int32_t x, int32_t y, int32_t z, uint32_t seed)
{
	return mix((uint32_t)x, mix((uint32_t)y, (uint32_t)z, seed), seed);
}

// How far down the beds a fold valley's top lies from its crest's: from
// sandstone (the first beds) to shale
const int32_t CREST_TO_VALLEY = 14;

// position in the repeating sequence of sedimentary beds (36 blocks: sand, mud, lime)
int32_t bed(int32_t depth, int32_t phase)
{
	return ((depth + phase) % 36 + 36) % 36;
}

// The rock of a bed. Each part of the cycle grades as the water that laid it deepened: a river's pebbles
// (conglomerate) under its sand, silt between the sand and the mud, mudstone in the mud's middle; the lime
// as chalk where the sea was open and deep (humid), dolostone where it dried in lagoons (arid). In a range
// the beds were baked too: sandstone to quartzite, lime to marble.
bool sedimentaryRock(Rock r)
{
	switch (r) {
	case Rock::Sandstone: case Rock::Shale: case Rock::Limestone: case Rock::Siltstone: case Rock::Mudstone:
	case Rock::Chalk: case Rock::Conglomerate: case Rock::Dolostone: return true;
	default: return false;
	}
}

// what water dissolves into caves: the carbonates
bool soluble(Rock r)
{
	return r == Rock::Limestone || r == Rock::Chalk || r == Rock::Dolostone || r == Rock::Marble;
}

Rock bedRock(const Strata &s, int32_t b)
{
	if (b < s.sands)
		return b < 2 && s.sands > 5 ? Rock::Conglomerate : s.crumpled ? Rock::Quartzite : Rock::Sandstone;
	if (b < s.limes) {
		const int32_t mud = b - s.sands, muds = s.limes - s.sands;
		return mud < 3 ? Rock::Siltstone : mud >= muds / 3 && mud < muds / 2 ? Rock::Mudstone : Rock::Shale;
	}
	if (s.crumpled)
		return Rock::Marble;
	return s.arid && b % 6 < 2 ? Rock::Dolostone : s.humid && b >= s.limes + 4 ? Rock::Chalk : Rock::Limestone;
}

} // namespace

Strata World::strata(const Place &at, const Ground &ground) const
{
	const stages::Timer timer(stages::Stage::Strata);
	const Grid &g = *m_grid;
	int32_t i = cell(at);
	Strata s;
	s.at = at;
	// a province's edge wanders: read it a little off this place (up to
	// half a cell), so it isn't the grid's straight cell edges (sprint 111)
	{
		std::array<int64_t, 3> w;
		for (int k = 0; k < 3; k++)
			w[k] = (int64_t)fbm(at, m_code.seed_hash + PROVINCE_EDGES + (uint32_t)k, 160, 3, HALF) * gridSphere().spacing() >> (2 * FRAC - PLACE_FRAC + 1);
		s.province = g.province[cell(placeOf((int64_t)at.x + w[0], (int64_t)at.y + w[1], (int64_t)at.z + w[2]))];
	}
	int32_t size = m_code.size;
	fix lumpy = noise(at, m_code.seed_hash + SEDIMENT, size / 300); // −1..1
	fix e = ground.column.elevation;

	switch (s.province) {
	case Province::Basin: {
		// deepest in the lowest basins: up to ~120 blocks of sediment (inland
		// basins on high ground keep at least 30)
		fix low = clamp(div(ratio(18, 100) - e, ratio(18, 100)), 0, ONE);
		s.sediment = 40 + floorInt(mul(toFix(70), low)) + floorInt(mul(toFix(12), lumpy));
		s.fold = 4;
		break;
	}
	case Province::OceanFloor: s.sediment = 6 + floorInt(mul(toFix(6), lumpy)); s.fold = 2; break;
	case Province::Shield: s.sediment = std::max(0, floorInt(mul(toFix(6), lumpy))); s.fold = 3; break;
	case Province::Orogen: s.sediment = std::max(0, floorInt(mul(toFix(10), lumpy))); s.fold = 20; break;
	case Province::Arc: s.sediment = std::max(0, floorInt(mul(toFix(5), lumpy))); s.fold = 10; break;
	case Province::Highland:
	case Province::Mare: s.sediment = 0; s.fold = 0; break; // nothing laid down by water
	default: s.sediment = std::max(0, floorInt(mul(toFix(5), lumpy))); s.fold = 6; break;
	}
	if (m_code.processes.eruptions > 0)
		s.sediment = 0; // lava on lava
	// beds rise and fall across the land: the folds, broad and gentle away from mountains
	s.tilt = floorInt(mul(toFix(s.fold), noise(at, m_code.seed_hash + FOLD, std::max(8, size / 400))));
	// the beds lie level: the ground's height says which one it cuts into
	// (valleys into older beds, hills keep younger ones; sprint 111: before,
	// one bed for the whole world's surface), and each basin sank and filled
	// by its own amount, so regions stand at their own depth in the stack
	s.phase = (int32_t)((m_code.seed_hash >> 4) % 36) + floorInt(mul(toFix(10), noise(at, m_code.seed_hash + PHASE, 6)))
			+ floorInt(mul(toFix(36), noise(at, m_code.seed_hash + PHASE + 1, 40))) - ground.terrain;
	s.pluton = (s.province == Province::Orogen || s.province == Province::Arc || s.province == Province::Shield) &&
			noise(at, m_code.seed_hash + PLUTON, std::max(8, size / 700)) > ratio(35, 100);
	// Fold ridges are their rock: thick folded sediment, hard sandstone cropping
	// out on the crests and weak shale along the valleys (each column's top bed
	// is set by where it lies on the ridge)
	s.crumpled = s.province == Province::Orogen;
	// a range's sutures: now and then a slab of the ocean that closed between its continents
	s.ophiolite = s.province == Province::Orogen && !s.pluton &&
			noise(at, m_code.seed_hash + OPHIOLITE, std::max(8, size / 900)) > ratio(55, 100);
	if (const Folds f = folds(at); f.height > 0 && m_code.processes.eruptions <= 0) {
		s.sediment = std::max(s.sediment, 60);
		s.tilt = 0;
		s.crumpled = false;
		s.phase = 36 + floorInt(mul(toFix(CREST_TO_VALLEY), ONE - f.crest));
	}
	s.humid = ground.column.wet > ratio(15, 100);
	s.arid = ground.column.wet < -ratio(20, 100);
	const fix dry = clamp(div(-ground.column.wet - ratio(5, 100), ratio(30, 100)), 0, ONE);
	const fix lime = s.province == Province::OceanFloor ? ONE : clamp(div(ground.column.wet, ratio(30, 100)), 0, ONE);
	s.sands = 8 + roundInt(6 * dry) - roundInt(2 * lime);
	s.limes = 26 - roundInt(6 * lime);
	// a limestone platform (World::karst): most of its beds are lime
	if (karst(at, ground.column.wet) > HALF) {
		s.sands = 2;
		s.limes = 8;
	}
	s.placer = between(g.placer, at);
	s.lava_province = s.province == Province::Volcanic || s.province == Province::Rift || s.province == Province::Arc;

	// a lid: shattered by impacts some 2 km down (Hiesinger & Head 2006), the
	// lava as deep as it pooled
	s.breccia = s.mare = 0;
	s.titanium = s.thin = 0;
	s.cold_trap = false;
	if (m_code.processes.regime == Regime::Lid) {
		s.breccia = std::max(1, floorInt(mul(m_height, ratio(2, 5) + lumpy / 10)));
		s.mare = ground.mare;
		s.titanium = between(g.titanium, at);
		s.thin = between(g.thin, at);
		// ice in the cold traps: crater floors 2 km down or more near a pole
		// of a body with no air to carry heat in, in shadow all year (a tenth
		// or so of the ground within 6° of the pole: Mazarico et al. 2011)
		s.cold_trap = !m_code.processes.water && fabsx(latitudeOf(at.dir())) > ratio(1466, 1000) && // 84°
				craters(at, Age::All) < -mul(m_height, ratio(40, 100));
	}

	// the nearest active crater's rim
	s.crater = 1 << 20;
	for (uint32_t k = g.volcano_start[i]; k < g.volcano_start[i + 1]; k++) {
		const Volcano &vo = g.volcanoes[g.volcano_list[k]];
		if (!vo.active)
			continue;
		const int64_t d = blocksFine(chord(at, Place(vo.at))) >> FRAC;
		s.crater = (int32_t)std::min<int64_t>(s.crater, std::abs(d - vo.crater));
	}
	return s;
}

Rock World::rock(const Strata &s, int32_t depth, int32_t y) const
{
	if (m_code.processes.stiff < ONE)
		return Rock::Ice; // an ice crust, as deep as anyone digs
	if (s.crater < 8 && depth < 6)
		return Rock::Obsidian; // glass where lava met the air at an active rim
	int32_t d = depth + s.tilt;
	if (s.crumpled) { // beds folded on themselves
		const std::array<int32_t, 3> p = solid(s.at, y);
		d += floorInt(mul(toFix(6), value3(p[0], p[1], p[2], m_code.seed_hash + FOLD, 24)));
	}
	if (d < s.sediment) {
		// mud is most of what settles (on Earth about 60% of sedimentary
		// rock is shale and mudstone, a quarter sandstone, the rest lime;
		// sprint 111, when soils began to weather from it)
		return bedRock(s, bed(d, s.phase));
	}
	int32_t under = d - s.sediment;
	if (s.province == Province::Highland || s.province == Province::Mare) {
		// basalt as deep as the lava, then the shattered crust, then the
		// crust: anorthosite, the light rock that floated on the young
		// body's molten surface (the lunar magma ocean)
		if (depth < s.mare)
			return Rock::Basalt;
		return depth < s.mare + s.breccia ? Rock::Breccia : Rock::Anorthosite;
	}
	switch (s.province) {
	case Province::Shield: return s.pluton ? Rock::Granite : Rock::Gneiss;
	case Province::Orogen:
		if (s.ophiolite) // the sea floor's mantle, soaked and shoved up: serpentinite over peridotite
			return under < 40 ? Rock::Serpentinite : Rock::Peridotite;
		// mud baked harder the deeper it was taken: slate, phyllite, schist, then gneiss
		return under < 12 ? Rock::Slate : under < 20 ? Rock::Phyllite : under < 34 ? Rock::Schist
				: s.pluton ? Rock::Granite : Rock::Gneiss;
	case Province::Arc: // an arc's magma is between basalt's and granite's: andesite, its ash, and diorite under
		return under < 30 ? (under % 11 < 2 ? Rock::Tuff : under % 11 < 3 ? Rock::Rhyolite : Rock::Andesite)
				: s.pluton ? Rock::Granite : Rock::Diorite;
	case Province::Volcanic:
	case Province::Rift: return under < 70 ? (under % 13 < 2 ? Rock::Tuff : Rock::Basalt) : Rock::Gabbro;
	case Province::Basin: return Rock::Granite;
	case Province::OceanFloor: return under < 30 ? Rock::Basalt : Rock::Gabbro; // the crust: lava over its own magma, slow-cooled
	default: return Rock::Granite;
	}
}

Ore World::ore(const Strata &s, Rock rock, int32_t depth, int32_t y) const
{
	if (depth < 3)
		return Ore::None;
	int32_t size = m_code.size;
	const std::array<int32_t, 3> p = solid(s.at, y);
	fix scale = HALF + m_code.ores; // the Ore richness setting: half to one and a half

	// a lid's: ice in the cold traps just under the dust, ilmenite in the
	// mare basalt (as rich as its lava's titanium), KREEP in the crust under
	// the thin side (the last of the magma ocean to freeze, where the
	// maria's lava came up through it)
	if (s.cold_trap && depth < 8)
		return Ore::Ice;
	if (rock == Rock::Basalt && depth < s.mare &&
			value3(p[0], p[1], p[2], m_code.seed_hash + ILMENITE, 8) > ONE - mul(mul(ratio(30, 100), s.titanium), scale))
		return Ore::Ilmenite;
	if ((rock == Rock::Anorthosite || rock == Rock::Breccia) && s.thin > ratio(60, 100) &&
			value3(p[0], p[1], p[2], m_code.seed_hash + KREEP, 16) > ONE - mul(s.thin - ratio(60, 100), scale))
		return Ore::Kreep;

	// sulfur crystals around an active vent
	if (s.crater < 12 && depth < 5 && blockHash(p[0], p[1], p[2], m_code.seed_hash + SULFUR) % 5 == 0)
		return Ore::Sulfur;

	// hydrothermal veins: hot water from the granite below left metals in cracks
	if ((s.province == Province::Orogen || s.province == Province::Arc || s.pluton) && depth > 5) {
		fix n = value3(p[0], p[1], p[2], m_code.seed_hash + VEIN, 28);
		if (fabsx(n) < mul(ratio(3, 100), scale)) {
			fix r = noise(s.at, m_code.seed_hash + METAL, std::max(8, size / 300));
			if (r < -ratio(35, 100))
				return rock == Rock::Granite ? Ore::Tin : Ore::Copper;
			if (r < ratio(25, 100))
				return Ore::Copper;
			if (r < ratio(55, 100))
				return Ore::Lead;
			return depth > 18 ? Ore::Gold : Ore::Copper;
		}
	}
	// magnetite pods in basalt
	if (rock == Rock::Basalt && value3(p[0], p[1], p[2], m_code.seed_hash + MAGNETITE, 10) > ONE - mul(ratio(16, 100), scale))
		return Ore::Magnetite;
	// banded iron: old sea floors in the shields, rusted by life's first oxygen
	if (s.province == Province::Shield && depth >= 8 && depth < 22 && (depth + s.phase) % 4 < 2 &&
			value3(p[0], p[1], p[2], m_code.seed_hash + BANDED, 48) > ratio(5, 100))
		return Ore::Iron;
	const bool sedimentary = sedimentaryRock(rock);
	if (sedimentary) {
		int32_t b = bed(depth + s.tilt, s.phase);
		// coal: swamp forests buried in the mud of humid basins
		if ((rock == Rock::Shale || rock == Rock::Mudstone) && s.humid && s.sediment > 20 && b >= 14 && b < 16)
			return Ore::Coal;
		// salt: seas that dried in arid basins
		if (s.arid && s.province == Province::Basin && b >= 4 && b < 7)
			return Ore::Salt;
		// flint: silica gathered into nodules in the chalk, along its beds
		// (a stone age's tools where the limestone comes up)
		if ((rock == Rock::Limestone || rock == Rock::Chalk) && b >= 9 && b < 11 &&
				value3(p[0], p[1], p[2], m_code.seed_hash + FLINT, 3) > ONE - mul(ratio(30, 100), scale))
			return Ore::Flint;
	}
	return Ore::None;
}

Cave World::cave(const Strata &s, Rock rock, int32_t depth, int32_t y, bool water_above) const
{
	fix amount = m_code.caves;
	if (amount < ratio(1, 64) || depth < 4 || (water_above && depth < 14))
		return Cave::None;
	const std::array<int32_t, 3> p = solid(s.at, y);
	fix scale = HALF + amount;

	// tunnels where two noise sheets cross; water dissolves limestone into networks
	fix width = mul(soluble(rock) ? ratio(7, 100) : ratio(28, 1000), scale);
	fix a = value3(p[0], p[1], p[2], m_code.seed_hash + CAVE_A, 20);
	if (fabsx(a) < width && fabsx(value3(p[0], p[1], p[2], m_code.seed_hash + CAVE_B, 20)) < width)
		return Cave::Air;

	// lava tubes: flat tunnels just under basalt flows near volcanoes, and in
	// the maria (their roofs fallen in are the Moon's skylights)
	if (rock == Rock::Basalt && depth < 16 &&
			(s.province == Province::Volcanic || s.province == Province::Rift || s.province == Province::Mare) &&
			[&] {
				// squashed in height (a block's place with its height stretched): flat tunnels
				const std::array<int32_t, 3> a = solid(s.at, y * 3), b = solid(s.at, y * 2);
				return fabsx(value3(a[0], a[1], a[2], m_code.seed_hash + TUBE, 24)) < ratio(5, 100) &&
						fabsx(value3(b[0], b[1], b[2], m_code.seed_hash + TUBE + 1, 30)) < ratio(12, 100);
			}())
		return Cave::Air;

	// deep caverns, their floors flooded: water, or lava under volcanic ground
	if (depth > 60 && value3(p[0], p[1], p[2], m_code.seed_hash + CAVERN, 56) > ratio(86, 100) - mul(amount, ratio(8, 100))) {
		if (s.lava_province && y < -90)
			return Cave::Lava;
		return y < -50 && m_code.processes.water ? Cave::Water : Cave::Air;
	}
	return Cave::None;
}

} // namespace terragen
