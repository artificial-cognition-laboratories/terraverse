// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/terragen/src/land/detail.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/stages.h"
#include "library/universe/worlds/gen/terra/terragen/src/world.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/shape/drainage.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/surface/lid.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/climate/climate.h"
#include "library/universe/space/system/planet.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/grid/plates.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/noise.h"
#include "library/universe/space/system/sun.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/parallel.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/progress.h"
#include "library/universe/worlds/gen/terra/terragen/src/land/rivers/water_top.h"
#include <algorithm>
#include <cmath>
#include <future>
#include <mutex>
#include <stdexcept>

namespace terragen {


World::Folds World::folds(const Place &at) const
{
	Folds out;
	if (m_fold_waves == 0)
		return out;
	const Tectonics &t = m_grid->tectonics;
	const fix weight = between(t.fold, at);
	if (weight <= 0)
		return out;
	const uint32_t seed = m_code.seed_hash + FOLDS;
	// contours of the way in from the belt's edge, wandering by a ridge or so,
	// finer too, so they bend, split and close (the Appalachians' zigzags, the
	// Zagros' whalebacks), not run parallel for a continent;
	// (the cell's fraction is what's kept: a cell's height fits a fix)
	const fix front = between(t.front, at) + fbm(at, seed, m_meander, 2, HALF) / 4 + fbm(at, seed + 2, m_meander * 4, 2, HALF) / 12;
	const fix u = (fix)((front * m_fold_waves) & (ONE - 1));
	const tuning::Folds &tf = m_code.tuning->folds;
	const fix up = u < tf.steep ? div(u, tf.steep) : div(ONE - u, ONE - tf.steep);
	out.crest = smooth(up);
	// each ridge plunges and dies out along its length, and the next takes over
	// (in patches: about half of a belt has standing ridges, the rest is worn low)
	const fix live = smooth(clamp(ratio(15, 100) + fbm(at, seed + 1, m_meander, 3, HALF) * 3, 0, ONE));
	const fix metres = toFix(tf.young_m) + mul(toFix(tf.old_m - tf.young_m), between(t.oldness, at));
	// (no steeper than the ridges are wide can carry)
	const fix most = (fix)std::min<int64_t>((m_cell_blocks / m_fold_waves) / 3, toFix(4000));
	out.height = mul(mul(std::min(mul(metres, m_metre), most), weight), live);
	return out;
}

fix World::karst(const Place &at, fix wet) const
{
	if (!m_code.processes.water || m_code.processes.eruptions > 0 || m_grid->province[cell(at)] != Province::Basin)
		return 0;
	const fix humid = smooth(clamp(div(wet - KARST_WET, ratio(30, 100)), 0, ONE));
	if (humid <= 0)
		return 0;
	const fix platform = smooth(clamp(fbm(at, m_code.seed_hash + KARST, KARST_WAVES, 2, HALF) * 4 - HALF, 0, ONE));
	return mul(humid, platform);
}

int32_t World::dolines(const Place &at, fix karst) const
{
	const int64_t tile = t_least > 0 ? blocksFine(t_least) : 0;
	if (karst <= 0 || tile * 2 >= toFix(DOLINE_WAVE))
		return 0;
	const int32_t waves = (int32_t)std::min<int64_t>(INT32_MAX / 4, (m_radius >> FRAC) * 6283 / 1000 / DOLINE_WAVE);
	const fix n = noise(at, m_code.seed_hash + KARST + 1, waves);
	if (n <= DOLINE_FROM)
		return 0;
	return floorInt(mul(toFix(DOLINE_DEEP), mul(karst, smooth(div(n - DOLINE_FROM, ONE - DOLINE_FROM)))));
}

fix World::craters(const Place &at, Age age) const
{
	const Grid &g = *m_grid;
	const int32_t i = cell(at);
	fix sum = m_craters.height(at, g.crater_from, age, t_least);
	for (uint32_t k = g.crater_start[i]; k < g.crater_start[i + 1]; k++) {
		const Crater &c = g.craters[g.crater_list[k]];
		if (c.young == (age == Age::Young))
			sum += Craters::shape(c, at);
	}
	return sum;
}

void World::dunes(const Place &at, fix surf, int32_t strand, Ground &out) const
{
	const stages::Timer timer(stages::Stage::Dunes);
	const Grid &g = *m_grid;
	const Column &c = out.column;
	if (c.biome == Biome::Snow || c.biome == Biome::Rock || c.biome == Biome::Tundra || c.biome == Biome::SeaIce)
		return;
	const Dir d = at.dir();
	const fix patch = clamp(HALF + fbm(at, m_code.seed_hash + DUNES + 1, m_meander / DUNE_PATCH, 2, HALF) * 3, 0, ONE);
	const fix sand = mul(std::max(alluvium(between(g.sediment, d)), ONE - hardness(d)), patch);
	const fix dry = clamp(div(-c.wet - DUNE_DRY, DUNE_DRIEST - DUNE_DRY), 0, ONE);
	// (only a desert's: steppe's grass holds its sand)
	const fix erg = c.biome == Biome::Desert ? mul(sand, smooth(dry)) : 0;
	fix fore = 0;
	if (surf > DUNE_SURF && out.terrain <= strand + FOREDUNE_BACK && hardness(d) < HALF && bySea(d))
		fore = mul(div(surf - DUNE_SURF, ONE - DUNE_SURF), ONE - div(toFix(std::max(0, out.terrain - strand)), toFix(FOREDUNE_BACK)));
	const fix amount = std::max(erg, fore);
	if (amount <= 0)
		return;
	const fix high = amount * DUNE_HIGH;
	fix dune; // (blocks, fixed: to a sixteenth on the ground, sprint 129; in whole blocks they were stairs)
	const int64_t tile = t_least > 0 ? blocksFine(t_least) : 0;
	if (tile * 2 >= toFix(DUNE_WAVE)) {
		// a far tile wider than half a wave: the field's mean, not its ridges
		dune = high / 2;
	} else {
		const Sphere::Spot spot = gridSphere().spot(d);
		const int64_t blocks = (int64_t)m_radius >> FRAC; // a radius, in blocks
		const fix sway = mul(fbm(at, m_code.seed_hash + DUNES, m_meander * 2, 2, HALF), DUNE_SWAY * 2);
		int64_t sum = 0;
		for (int k = 0; k < 3; k++) {
			const int32_t i = spot.cells[k];
			const fix wx = g.wind[0][i], wy = g.wind[1][i], wz = g.wind[2][i];
			const fix w = sqrt(mul(wx, wx) + mul(wy, wy) + mul(wz, wz));
			if (w <= 0)
				continue;
			// how far downwind, in blocks: the place against the wind's line
			const __int128 along = ((__int128)at.x * div(wx, w) + (__int128)at.y * div(wy, w) + (__int128)at.z * div(wz, w)) >> FRAC;
			const int64_t s = (int64_t)(along * blocks >> PLACE_FRAC);
			// its phase in its wave (0..1), swayed
			const fix t = (fix)((((int64_t)(s << FRAC) / DUNE_WAVE) + sway) & (ONE - 1));
			const fix h = t < DUNE_STOSS ? smooth(div(t, DUNE_STOSS)) : ONE - div(t - DUNE_STOSS, ONE - DUNE_STOSS);
			sum += (int64_t)h * spot.weights[k];
		}
		dune = mul((fix)(sum >> FRAC), high);
	}
	if (dune < ONE && amount < HALF)
		return;
	const int32_t before = out.terrain;
	out.setFine(out.fine() + (dune >> (FRAC - 4)));
	out.dune = std::max(0, out.terrain - before); // (its whole blocks, its sand's depth)
	out.bare = false;
	out.column.biome = erg >= fore ? Biome::Desert : Biome::Beach;
}

int32_t World::mareRelief(const Place &at) const
{
	const uint32_t seed = m_code.seed_hash;
	fix out = 0;
	// a ridge along the zero line of a noise, where a slower one lets it
	const fix w = fbm(at, seed + WRINKLE, m_meander / 8, 4, HALF);
	if (noise(at, seed + WRINKLE + 1, m_meander / 16) > 0) {
		const fix x = std::max<fix>(0, ONE - div(std::abs(w), ratio(4, 100)));
		out += mul(toFix(WRINKLE_M), mul(x, x));
	}
	// a rille: narrower, longer, rarer, cut down
	const fix r = fbm(at, seed + RILLE, m_meander / 8, 4, HALF);
	if (noise(at, seed + RILLE + 1, m_meander / 16) > ratio(35, 100)) {
		const fix x = std::max<fix>(0, ONE - div(std::abs(r), ratio(1, 100)));
		out -= mul(toFix(RILLE_M), smooth(x));
	}
	// a dome where a fine noise peaks, in a few fields of them
	const fix d = noise(at, seed + DOME, m_meander / 2);
	if (d > ratio(70, 100) && noise(at, seed + DOME + 1, m_meander / 8) > ratio(20, 100)) {
		const fix x = div(d - ratio(70, 100), ratio(30, 100));
		out += mul(toFix(DOME_M), smooth(x));
	}
	return floorInt(mul(out, m_metre));
}

bool World::rayed(const Place &at) const
{
	for (size_t k = 0; k < m_rayed.size(); k++) {
		const Crater &c = m_rayed[k];
		const int64_t d = chord(at, c.at);
		if (d >= 10 * c.radius || d == 0)
			continue;
		if (d < c.radius * 3 / 2)
			return true; // its bright ejecta, all round
		// streaks: a noise of the way out from it, so a streak runs straight
		// out; fewer the further, out to ten radii
		const Place way = placeOf((int64_t)at.x - c.at.x, (int64_t)at.y - c.at.y, (int64_t)at.z - c.at.z);
		const fix r = (fix)((d << FRAC) / c.radius);
		const fix streak = fbm(way, m_code.seed_hash + RAY + (uint32_t)k, 40, 3, HALF);
		if (streak > ratio(30, 100) + div(r - ratio(15, 10), toFix(30)))
			return true;
	}
	return false;
}

int32_t World::flexed(const Place &at) const
{
	const fix flexing = m_code.processes.flexing;
	if (flexing <= 0)
		return 0;
	const uint32_t seed = m_code.seed_hash;
	const fix amount = std::min<fix>(flexing, ONE);
	// Cracks: long double ridges along noises' zero lines, in several sets
	// that cross, each only where a slower noise lets it: harder flexing, more
	fix ridges = 0;
	static const int WAVES[] = { 16, 12, 8, 6 };
	const fix allowed = ratio(60, 100) - mul(amount, ratio(80, 100));
	for (int k = 0; k < 4; k++) {
		// (dying out over a stretch, not stopped dead at the gate's edge)
		const fix open = clamp(div(noise(at, seed + LINEA + k * 2 + 1, m_meander / 32) - allowed, ratio(10, 100)), 0, ONE);
		if (open <= 0)
			continue;
		const fix x = div(std::abs(fbm(at, seed + LINEA + k * 2, m_meander / WAVES[k], 3, HALF)), ratio(2, 100));
		if (x < ONE) // two crests with a trough down the crack
			ridges = std::max(ridges, mul(open, mul(toFix(4), mul(x, ONE - x))));
	}
	fix out = mul(toFix(RIDGE_M), ridges);
	// Chaos: under the hardest flexing, warm ice rose and broke the shell into
	// rafts tilted in a lower, jumbled matrix
	const fix strong = clamp((amount - HALF) * 2, 0, ONE);
	if (strong > 0) {
		const fix patch = mul(strong, clamp(div(fbm(at, seed + CHAOS, m_meander / 16, 3, HALF) - ratio(25, 100), ratio(5, 100)), 0, ONE));
		if (patch > 0) {
			const fix raft = fbm(at, seed + CHAOS + 1, m_meander * 2, 3, HALF);
			const fix jumble = raft > 0 ? mul(toFix(CHAOS_M), std::min<fix>(ONE, raft * 4)) : mul(toFix(CHAOS_M), raft) - toFix(CHAOS_M) / 2;
			out = mul(out, ONE - patch) + mul(jumble, patch);
		}
	}
	return floorInt(mul(out, m_metre));
}

static fix dotOf(const Dir &a, const Dir &b) { return mul(a.x, b.x) + mul(a.y, b.y) + mul(a.z, b.z); }

int32_t World::canyoned(const Place &at) const
{
	const Dir d = at.dir();
	fix deepest = 0;
	for (size_t k = 0; k < m_grid->canyons.size(); k++) {
		const Canyon &c = m_grid->canyons[k];
		const fix along = atan2(dotOf(d, c.way), dotOf(d, m_grid->rise));
		if (along <= c.from || along >= c.to)
			continue;
		const uint32_t seed = m_code.seed_hash + CANYON + (uint32_t)k;
		// wandering, and wide and narrow by turns; each end pinches out
		const fix off = std::abs(dotOf(d, c.pole) + fbm(d, seed, m_meander / 8, 3, HALF) / 40);
		const fix ends = std::min<fix>(ONE, div(std::min(along - c.from, c.to - along), ratio(15, 100)));
		const fix wide = mul(mul(c.half, ends), ratio(70, 100) + fbm(d, seed + 1, m_meander / 4, 3, HALF) / 2);
		if (wide <= 0 || off >= wide)
			continue;
		// steep walls round a flat floor
		deepest = std::max(deepest, mul(mul(c.depth, ends), smooth(std::min<fix>(ONE, div(wide - off, wide) * 3))));
	}
	return -floorInt(mul(deepest, m_height));
}

World::Terrain World::terrain(const Place &at, fix elevation) const
{
	const stages::Timer timer(stages::Stage::Terrain);
	const Grid &g = *m_grid;
	if (g.crater_stamp.empty())
		return { surface(elevation, at), 0 };
	// the pool's level, flat, from the flooded cells round the place (as a
	// lake's): read between cells it would slope and its edge would be the
	// cells' triangles
	const Sphere::Spot spot = gridSphere().spot(at.dir());
	fix level = INT32_MIN;
	for (int32_t i : spot.cells)
		if (g.mare[i] > 0)
			level = std::max(level, g.mare_level[i]);
	// the land as it was before the lava (the grid's cells hold it raised to
	// the level), without the young craters the grid holds, and the old
	// exactly, less what its cells say of them
	const fix lava = level == INT32_MIN ? 0 : between(g.mare, at);
	const fix young = between(g.crater_young, at);
	fix t = surface(elevation - lava - young, at) + craters(at, Age::Old) - mul(between(g.crater_stamp, at), m_height);
	int32_t mare = 0;
	// the lava filled what was lower than its level, so its shore follows the land
	if (level != INT32_MIN) {
		const int32_t top = floorInt(mul(level, m_height));
		if (toFix(top) > t) {
			mare = top - floorInt(t);
			// (set level: a whole block, flat)
			t = toFix(top);
			// and its own relief, fading in from the shore (rilles don't cut
			// through to the ground under it)
			const int32_t relief = std::max(mareRelief(at) * std::min(mare, 8) / 8, 1 - mare);
			mare += relief;
			t += toFix(relief);
		}
	}
	return { t + craters(at, Age::Young) + toFix(flexed(at) + canyoned(at)), mare };
}

void World::delta(const Place &at, Ground &out, bool arms) const
{
	const stages::Timer timer(stages::Stage::Delta);
	// (a river or a lake already here keeps its water: the fan's built round them)
	if (m_delta_at.empty() || out.kind == Water::Lake || out.kind == Water::River)
		return;
	const int16_t k = m_delta_at[cell(at)];
	if (k < 0)
		return;
	const Delta &d = m_deltas[k];
	// where it is from the apex: along the fan and across it, blocks (fixed)
	const int64_t v[3] = { blocksFine((int64_t)at.x - d.apex.x), blocksFine((int64_t)at.y - d.apex.y), blocksFine((int64_t)at.z - d.apex.z) };
	const int64_t along = (v[0] * d.sea[0] + v[1] * d.sea[1] + v[2] * d.sea[2]) >> FRAC;
	const int64_t across = (v[0] * d.side[0] + v[1] * d.side[1] + v[2] * d.side[2]) >> FRAC;
	// the fan: a lobe round a point part way out, its edge wandering by noise
	// (a bird's foot where the arms push out, a cuspate front between)
	const int64_t mid = d.radius / 4;
	const int64_t ox = (along - mid) >> 8, oy = across >> 8;
	const int64_t dist = (int64_t)isqrt((uint64_t)(ox * ox + oy * oy)) << 8;
	const fix lobe = fbm(at, m_code.seed_hash + DELTAS, m_meander * 2, 3, HALF);
	const int64_t reach = d.radius * 3 / 4 + mulShift(d.radius, lobe / 2, FRAC);
	if (dist >= reach)
		return;
	// (how far out, 0 in the middle, 1 at the fan's edge; and from the apex)
	const fix rim = (fix)std::min<int64_t>(ONE, (dist << FRAC) / std::max<int64_t>(1, reach));
	const fix out_by = (fix)std::clamp<int64_t>((along << FRAC) / std::max<int64_t>(1, d.radius), 0, ONE);
	// its top: a block or two over the sea, shoaling under it at the rim
	const int32_t top = rim < ratio(90, 100) ? 1 + (rim < HALF) : roundInt(mul(toFix(-3), div(rim - ratio(90, 100), ratio(10, 100))));
	if (out.terrain >= top && out.terrain > 2)
		return; // (higher ground, as the land was)
	if (!arms) {
		if (top > out.terrain) {
			out.setLevel(top);
			if (out.kind == Water::Sea && out.terrain >= out.water)
				out.kind = Water::None;
		}
		return;
	}
	if (out.kind != Water::None && out.kind != Water::Sea)
		return;
	// the distributaries: from the apex out at their own angles, swinging as they go
	for (int a = 0; a < d.arms; a++) {
		const uint32_t h = plates::mix((uint32_t)a, d.hash, DELTAS);
		// (an arm's angle across the fan, as across per along, to the fan's own spread)
		const fix slope = mul(DELTA_SPREAD, ratio(85, 100)) * (2 * a + 1 - d.arms) / d.arms + (fix)((h & 0x3fff) - 0x2000);
		const fix swing = fbm(at, h, m_meander * 3, 2, HALF);
		const int64_t line = mulShift(std::max<int64_t>(0, along), slope + swing / 3, FRAC);
		// (narrower than the river by how many it's split into, and narrowing out)
		const int64_t half = std::max<int64_t>(toFix(1), mulShift(d.width / 6, ONE - out_by / 2, FRAC));
		// (from the apex, round where they start)
		const int64_t off = std::abs(across - line), behind = std::max<int64_t>(0, -along);
		if ((behind >> 8) * (behind >> 8) + (off >> 8) * (off >> 8) < (half >> 8) * (half >> 8)) {
			out.atMost(-1 - (out_by < HALF));
			out.water = 0;
			out.kind = Water::River;
			out.column.biome = Biome::Marsh;
			return;
		}
	}
	if (out.kind == Water::None && m_code.processes.life && out.column.heat > MARSH_COLD && out.terrain <= 2) {
		// between them, reeds and standing pools
		out.column.biome = Biome::Marsh;
		if (fbm(at, m_code.seed_hash + MARSH_POOLS, m_meander * 16, 3, HALF) > ratio(32, 100)) {
			out.water = out.terrain;
			out.setLevel(out.terrain - 1);
			out.kind = Water::Lake;
		}
	}
}

} // namespace terragen
