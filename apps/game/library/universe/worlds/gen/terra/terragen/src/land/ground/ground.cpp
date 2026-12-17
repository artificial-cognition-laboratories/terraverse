// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/terragen/src/planet/shape/flatland.h"
#include "library/universe/worlds/gen/terra/terragen/src/land/detail.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/stages.h"
#include "library/universe/worlds/gen/terra/terragen/src/world.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/shape/drainage.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/surface/lid.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/climate/climate.h"
#include "library/universe/space/system/system.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/grid/plates.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/noise.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/parallel.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/progress.h"
#include "library/universe/worlds/gen/terra/terragen/src/land/rivers/water_top.h"
#include <algorithm>
#include <cmath>
#include <future>
#include <mutex>
#include <stdexcept>

namespace terragen {


Ground World::ground(const Place &at, fix sun) const
{
	const stages::Timer timer(stages::Stage::Ground);
	const Grid &g = *m_grid;
	const Sphere &sphere = gridSphere();
	Column c = column(at, sun);
	const Terrain land = terrain(at, c.elevation);
	const int32_t mare = land.mare;
	Ground out{ floorInt(land.top), 0, Water::None, c, 0 };
	out.frac = (land.top - toFix(out.terrain)) >> (FRAC - 4);
	out.mare = mare;
	// a lifeless body's dust is dark where lava lies (the column's own guess is the cells')
	if (!m_code.processes.life)
		out.column.biome = bareBiome(at.dir(), mare > 0 && !rayed(at));
	// a flat world stands at its one level: no relief, water or volcanoes over
	// it, its biome the climate's alone (never a beach: there's no sea)
	if (m_code.relief == Relief::Flat) {
		out.terrain = flatland::BLOCKS;
		out.frac = 8;
		out.mare = 0;
		if (out.column.biome == Biome::Beach && m_code.processes.life)
			out.column.biome = classify(ratio(3, 100), out.column.heat, out.column.wet, out.column.season);
		return out;
	}
	// volcanoes stand on the land (or rise from the sea floor to islands)
	const tuning::Parts &parts = m_code.tuning->parts; // (each on but in the lab's views)
	const Volcanic vol = parts.volcanic ? volcanic(at, m_code.processes.water ? c.wet : -ONE) : Volcanic{};
	const int32_t raise = vol.raise, floor = vol.floor;
	if (raise > 0)
		out.terrain += raise;
	// a young lava plain over the land (not the sea's floor), bare where it's
	// the youngest's
	if (vol.plain > 0 && out.terrain >= 1) {
		out.terrain += vol.plain;
		if (vol.fresh && m_code.processes.life)
			out.column.biome = Biome::Rock;
	}
	if (floor != INT32_MIN) {
		out.atLeast(floor);
		if (vol.lava != INT32_MIN && vol.lava > out.terrain && vol.lava > 1) {
			out.water = vol.lava; // an active crater: a lava lake
			out.kind = Water::Lava;
			return out;
		}
		if (vol.pool != INT32_MIN && vol.pool > out.terrain && vol.pool > 1) {
			out.water = vol.pool; // a crater lake
			out.kind = Water::Lake;
			return out;
		}
	}
	const fix surf = m_code.processes.water ? between(g.surf, at.dir()) : 0;
	const int32_t strand = BEACH_TOP + floorInt(surf * BERM);
	if (!m_code.processes.water)
		return out; // no water: its basins stand dry
	// a hard coast rises as a cliff: the land's first metres stood up three
	// times as steep, to CLIFF_M over the sea (so inland it's only lifted by
	// that, and the lift fades where the rock softens: no steps)
	if (parts.cliffs && out.terrain >= 1) {
		const int32_t cliff = std::max(CLIFF_MIN, floorInt(mul(toFix(CLIFF_M), m_metre)));
		const fix hard = clamp(div(hardness(at.dir()) - ratio(40, 100), ratio(40, 100)), 0, ONE);
		out.setFine(out.fine() + (hard * std::min(out.terrain * 3, cliff) >> (FRAC - 4)));
	}
	// the beach is the strand: a coastal plain past a few blocks over the
	// sea is the land's biome (rivers' and lakes' strands come below)
	if (out.column.biome == Biome::Beach && out.terrain > strand && m_code.processes.life)
		out.column.biome = classify(ratio(3, 100), out.column.heat, out.column.wet, out.column.season);
	if (parts.dunes && out.terrain >= 1 && m_code.processes.life)
		dunes(at, surf, strand, out);
	if (out.terrain < 0) {
		out.kind = Water::Sea;
		out.water = 0;
	}
	delta(at, out, false);

	// Lakes: the grid's lake mask, between cell centres. Inside the outline the
	// floor drops under the lake's level; on the rim the ground holds it in.
	// Lakes and rivers are read at a place a little way off, by smooth noise
	// (no steeper than this: steeper, the warp folds and a wide river breaks
	// into pools): alone, lakes' outlines would
	// be the cells' triangles and rivers the straight runs between centres.
	// Both use the same warp, so rivers still run into their lakes.
	constexpr int NEAR = 8; // fractional bits of a river position here (below)
	std::array<int64_t, 3> wander; // the warp in blocks, to 1/256
	Place warped = at;
	{
		std::array<int64_t, 3> w;
		const std::array<fix, 3> by = m_warp.at(at, t_least > 0 ? blocksFine(t_least) : 0);
		for (int k = 0; k < 3; k++) {
			const fix f = by[(size_t)k];
			// (f cells, at a place's precision: as unwarped() takes it back off)
			w[k] = (int64_t)f * sphere.spacing() >> (2 * FRAC - PLACE_FRAC);
			wander[k] = mulShift(f, m_cell_blocks, FRAC) >> (FRAC - NEAR);
		}
		warped = placeOf((int64_t)at.x + w[0], (int64_t)at.y + w[1], (int64_t)at.z + w[2]);
	}
	const Sphere::Spot spot = sphere.spot(warped.dir());
	fix mask = 0;
	for (int k = 0; k < 3; k++)
		mask += g.lake[spot.cells[k]] ? spot.weights[k] : 0;
	if (mask > 0)
		mask += fbm(at, m_code.seed_hash + SHORE + 1, m_meander * 4, 3, HALF) / 4;
	// a lake's level, from its cells here or beside them: the water may reach
	// a cell past its outline, as far as the ground under its level does (the
	// fill holds the cells round a lake above it, but where it spills)
	int32_t level = INT32_MIN;
	for (int32_t i : spot.cells) {
		if (g.lake[i])
			level = std::max(level, waterBlocks(g.lake_level[i]));
		for (const int32_t *p = sphere.neighboursBegin(i); p != sphere.neighboursEnd(i); p++)
			if (g.lake[*p])
				level = std::max(level, waterBlocks(g.lake_level[*p]));
	}
	if (level != INT32_MIN) {
		// The shore is where the land itself dips under the level: its bays,
		// points and islands are the ground's, not the cells' triangles. The
		// core is water whatever (a lake's there by the grid), deepening from
		// the shore.
		// (the sea beside a lake stays the sea)
		const bool core = mask >= ratio(3, 4), below = out.terrain < level && out.kind != Water::Sea;
		if (core || below) {
			const int32_t depth = 1 + roundInt(mul(clamp(mask - HALF, 0, HALF), toFix(12)));
			out.atMost(level - depth);
			out.water = level;
			out.kind = Water::Lake;
		} else {
			// a soft shore is a strand of sand round the water (sprint 97)
			if (m_code.processes.life && out.terrain <= level + 1 && hardness(at.dir()) < HALF)
				out.column.biome = Biome::Beach;
		}
	}

	// Rivers: the nearest river segment within reach of this column, from
	// the cells within three spacings of it. Positions are blocks from this
	// column, straight through the planet (this near, the same as along it),
	// to 1/256 of a block: three spacings on a large planet are tens of
	// thousands of blocks, whose squares wouldn't fit 64 bits at 1/65 536.
	const int64_t reach = 3 * m_cell_blocks + toFix(4);
	const auto offset = [&](const Dir &d) {
		const Place c(d);
		const auto along = [&](int64_t u) { return blocksFine(u) >> (FRAC - NEAR); };
		return std::array<int64_t, 3>{ along((int64_t)c.x - at.x) - wander[0], along((int64_t)c.y - at.y) - wander[1],
			along((int64_t)c.z - at.z) - wander[2] };
	};
	int64_t best_gap = INT64_MAX; // blocks, fixed (64 bits: a far segment's gap doesn't fit 32)
	int64_t next_gap = INT64_MAX; // the next nearest run's: where two meet, the bend's inside is rounded
	int32_t best_level = 0, best_part = 16; // its water's top node, and the sixteenths of it filled
	int64_t best_half = 0;
	int64_t best_dist = 0;
	int64_t best_bar = 0; // how wide the point bar is here (blocks, fixed)
	int64_t best_flow = 0; // the nearest run's flow (1 a river's least)
	int32_t best_pool = 0; // how much deeper the bed is in a fall's plunge pool
	int64_t best_surface = 0; // its water's top, unrounded (blocks over the sea, fixed)
	fix best_t = 0;           // how far down its run
	fix best_grade = 0;    // how steeply it runs there (rise over run)
	int best_bend = 0; // the column's side of the bend: 1 inside (a bar), −1 outside (a cut bank), 0 on a straight
	bool best_braided = false;
	river::Kind best_kind = river::Kind::Confined;
	bool best_barred = false; // this bend's one with a point bar
	int32_t best_along = 0, best_across = 0, best_run = -1; // blocks along and across the nearest run's line
	// (in a lake or the sea, the river is the water there: no channel, no banks)
	const bool open = out.kind != Water::Lake && out.kind != Water::Sea;
	// a far tile's width (blocks, fixed; 0 for a block), and the least a run
	// drains to be drawn on it: SHOWN cells of rain per tile's area in cells
	const int64_t tile = t_least > 0 ? blocksFine(t_least) : 0;
	const int64_t cells = tile > 0 ? (tile << FRAC) / std::max<int64_t>(m_cell_blocks, 1) : 0; // tile in cells, fixed
	// (never a creek: on a smooth slope the grid's runs lie parallel, a herringbone a map never shows)
	const int64_t shown = std::max<int64_t>(g.river_threshold, mulShift(mulShift(cells, cells, FRAC), SHOWN, FRAC));
	for (int32_t i : sphere.around(cell(at), [&](int32_t k) {
			return open && blocksFine(chord(Place(sphere.centre(k)), at)) <= reach; })) {
		int32_t r = g.receiver[i];
		// (a run from one lake cell to another is under the lake: none)
		if (!open || !drawn(i) || r < 0 || (g.lake[i] && g.lake[r]) || m_runs[i].run == 0)
			continue;
		const std::array<int64_t, 3> a = offset(sphere.centre(i)), b = offset(sphere.centre(r));
		const int64_t sx = b[0] - a[0], sy = b[1] - a[1], sz = b[2] - a[2];
		const int64_t len2 = (sx * sx + sy * sy + sz * sz) >> NEAR;
		if (len2 == 0)
			continue;
		// closest point on the segment to the origin (this column)
		const int64_t along = -((a[0] * sx + a[1] * sy + a[2] * sz) >> NEAR);
		fix t = (fix)std::clamp<int64_t>((along << FRAC) / len2, 0, ONE);
		const int64_t px = a[0] + ((sx * t) >> FRAC), py = a[1] + ((sy * t) >> FRAC), pz = a[2] + ((sz * t) >> FRAC);
		const RunShape &shape = m_runs[i];
		const int64_t flow = (g.drained[i] << FRAC) / g.river_threshold; // 1 = a river
		// Far tiles (World::Coarse) draw the network as a map does: a run that
		// drains enough for the tile's size, at least a tile wide
		// so every tile it crosses shows it (alone, a river narrower than a
		// tile was missed by most of the tiles it crossed: few rivers, dashed)
		if (tile > 0 && g.drained[i] < shown)
			continue;
		const int64_t width = shape.width, half = t_widened ? std::max(width / 2, tile * 40 / 100) : width / 2;
		int bend = 0;
		int64_t bar = 0;
		int32_t run_along = 0, run_across = 0, loop = 0;
		int64_t dist = (int64_t)isqrt((uint64_t)(px * px + py * py + pz * pz)) << (FRAC - NEAR);
		{
			const int64_t len = std::max<int64_t>(1, (int64_t)isqrt((uint64_t)(len2 << NEAR))); // 1/256 blocks
			// across: the column against the run's side (run × up, the column's own up)
			const int64_t ux = at.x >> 16, uy = at.y >> 16, uz = at.z >> 16;
			const int64_t nx = (sy * uz - sz * uy) >> 14, ny = (sz * ux - sx * uz) >> 14, nz = (sx * uy - sy * ux) >> 14;
			const int64_t across = ((a[0] * nx + a[1] * ny + a[2] * nz) / len) << (FRAC - NEAR);
			// and along it from its start (blocks, fixed; past either end too)
			const int64_t x = (along << FRAC) / len;
			// the nearest point of its line (square to the line, not across
			// the run: the river doesn't swell where it runs steeply across)
			const RiverLine::Near n = shape.line.nearest(x, -across);
			t = n.t;
			dist = n.dist;
			run_along = (int32_t)(n.along >> FRAC);
			run_across = (int32_t)(n.across >> FRAC);
			loop = n.loop;
			// inside a bend the water slows and lays its load down (a bar,
			// widest where it turns sharpest); outside it cuts the bank
			bend = n.curve == 0 || n.across == 0 ? 0 : (n.curve > 0) == (n.across > 0) ? 1 : -1;
			bar = mulShift(width, std::abs(n.curve), FRAC);
		}
		if (dist - half >= best_gap) {
			next_gap = std::min(next_gap, dist - half);
		} else {
			next_gap = best_gap;
			best_gap = dist - half;
			best_half = half;
			best_dist = dist;
			best_bar = bar;
			best_bend = bend;
			best_braided = shape.braided;
			best_kind = shape.kind;
			{
				// (a kind's share of its bends barred, bend by bend)
				uint32_t h = ((uint32_t)i * 0x9e3779b1u) ^ ((uint32_t)loop * 0x85ebca77u) ^ m_code.seed_hash;
				h ^= h >> 15;
				h *= 0x2c1b3c6du;
				h ^= h >> 12;
				best_barred = (fix)(h & (ONE - 1)) < river::look(shape.kind).bars;
			}
			best_along = run_along;
			best_across = run_across;
			best_run = i;
			// the run's profile (profileRuns), between its points
			const int32_t *profile = World::profile(i);
			const int64_t along_points = (int64_t)t * PROFILE;
			const int j = (int)std::min<int64_t>(PROFILE - 1, along_points >> FRAC);
			const fix within = (fix)(along_points - ((int64_t)j << FRAC));
			best_grade = (fix)std::clamp<int64_t>(((int64_t)std::max(0, profile[j] - profile[j + 1]) << (2 * FRAC)) /
					std::max<int64_t>(ONE, shape.run / PROFILE), 0, toFix(4));
			// Falls: where the run drops steeply over hard rock, the drop isn't a
			// ramp but a step at a lip of the harder bed: level above it, a
			// plunge pool below (the walls cut back to the lower water make the
			// gorge). On soft rock or a gentler drop, a ramp: rapids.
			const int32_t drop = profile[j] - profile[j + 1];
			const int64_t piece = std::max<int64_t>(ONE, shape.run / PROFILE) >> FRAC; // blocks
			const fix hard = mul(HARD[(int)g.province[i]], ONE - alluvium(g.sediment[i]));
			if (drop >= FALL_LEAST && hard >= FALL_HARD && (int64_t)drop * FALL_GRADE >= piece) {
				uint32_t h = ((uint32_t)i * 0x9e3779b1u) ^ ((uint32_t)j * 0x85ebca77u) ^ m_code.seed_hash;
				h ^= h >> 15;
				const fix lip = ratio(25, 100) + (fix)(h % (HALF + 1));
				best_level = std::max<int32_t>(0, within < lip ? profile[j] : profile[j + 1]);
				best_part = 16;
				best_surface = toFix(best_level + 1);
				// (the pool: a few blocks past the foot, as deep as a third of the fall)
				const int64_t past = (int64_t)(within - lip) * piece >> FRAC; // blocks
				best_pool = within >= lip && past < (int64_t)drop * 2 ? drop / 3 : 0;
			} else {
				// a ramp: the surface down it to a sixteenth (a whole block at a time, it
				// stepped: a staircase of level pools)
				const int64_t level = std::max<int64_t>(0, lerp(toFix(profile[j]), toFix(profile[j + 1]), within));
				const WaterTop top = waterTop(level);
				best_level = top.node;
				best_part = top.part;
				best_surface = level + ONE;
				best_pool = 0;
			}
			best_flow = flow;
			best_t = t;
		}
	}
	// Where runs meet at an angle, each alone a band with round ends, the
	// bend's outside is round and its inside a notch: the two distances'
	// smooth minimum fills the inside with a curve about a channel wide
	if (next_gap != INT64_MAX && best_gap != INT64_MAX) {
		const int64_t k = std::max<int64_t>(toFix(2), 2 * best_half);
		const int64_t h = std::max<int64_t>(0, k - (next_gap - best_gap));
		const int64_t in = (h * h / k) / 4;
		best_gap -= in;
		best_dist = std::max<int64_t>(0, best_dist - in);
	}
	// a point bar: inside a bend, as wide as the river, at the water's level
	// (gravel and sand: a beach of the river's)
	if (best_gap != INT64_MAX) {
		out.river_width = 2 * best_half;
		out.river_dist = best_dist;
		out.river_level = best_level;
		out.river_slope = best_grade;
		out.river_bend = (int8_t)best_bend;
		out.river_braided = best_braided;
		out.river_cell = best_run;
		out.river_along = best_along;
		out.river_t = best_t;
		// (as far as its banks: past them, a stream's or none, never a river's far off)
		if (best_gap < toFix(BANK)) {
			out.surface = best_surface;
			// (its banks' lip: their top's a block over the node at its lip's height)
			out.brim = std::max<int64_t>(0, toFix(best_level + river::look(best_kind).lip + 1) - best_surface);
		}
	}
	// a braided river's bars: islands at its water's level, among its channels
	bool braid_bar = false;
	if (best_braided && tile == 0 && best_gap != INT64_MAX && best_dist + ONE < best_half) {
		// (laid along the flow: BRAID_LONG times as long as they're wide)
		const int32_t wave = (int32_t)std::max<int64_t>(4, mulShift(2 * best_half, BRAID_BAR, FRAC) >> FRAC);
		braid_bar = value3(best_along, best_across * BRAID_LONG, best_run, m_code.seed_hash + BRAIDS, wave) > BRAID_DRY;
	}
	if (best_bend > 0 && best_barred && best_dist >= best_half && best_dist < best_half + best_bar && out.kind == Water::None &&
			out.terrain > best_level) {
		out.river_bar = true;
		out.setLevel(best_level);
		if (m_code.processes.life)
			out.column.biome = Biome::Beach;
	} else if (best_gap < toFix(BANK)) {
		if (braid_bar) {
			out.river_bar = true;
			out.setLevel(best_level);
			out.kind = Water::None;
		} else if (best_dist < best_half) {
			// the channel: a bed under the water, deepest mid-stream
			int32_t depth = 1 + (int32_t)std::min<int64_t>(3, (((best_half - best_dist) >> 1) + HALF) >> FRAC);
			// (counted down from its surface, not its top node: under a node only part
			// full, a block lower, so the water's never thinner than its depth)
			out.atMost(best_level - depth - best_pool - (best_part < 16));
			if (out.kind == Water::None || best_level > out.water) {
				out.water = best_level;
				out.water_part = best_part;
				out.kind = Water::River;
			}
		} else if (out.terrain < best_level + river::look(best_kind).lip) {
			// the bank holds the river in, its lip over the water its kind's
			out.setLevel(best_level + river::look(best_kind).lip);
		}
	}
	// The ground beside a run slopes down to it: where the land stands over
	// its water, it's cut back to banks rising from the lip at its kind's
	// slope, twice that on a bend's outside, where the water cuts (the
	// river's cut into the land; the land never holds it up)
	if (best_gap != INT64_MAX && best_dist >= best_half && out.kind == Water::None) {
		const int64_t out_from = std::min<int64_t>(best_dist - best_half, toFix(1 << 14));
		const fix bank = river::look(best_kind).bank * (best_bend < 0 ? 2 : 1);
		// (in 64 bits: a far column times a steep bank passes a fix)
		// (in sixteenths: the bank's a slope, not steps)
		const int64_t rise = std::min<int64_t>(mulShift(out_from, bank, FRAC) >> (FRAC - 4), 1 << 24);
		out.setFine(std::min<int64_t>(out.fine(), (int64_t)(best_level + river::look(best_kind).lip) * 16 + 8 + rise));
	}
	// Streams: the wet channels below the grid's rivers, on their own beds
	// (none through a cone: it stands on what they drained; on a far tile,
	// only a level whose channels are long next to the tile)
	if (raise <= 0 && floor == INT32_MIN && out.kind == Water::None && out.terrain > 1 && best_gap > toFix(BANK))
		if (const Streams::Read *stream = streamsRead(at)) {
			const bool shown = stream->level >= 0 && (m_streams->spacing(stream->level) << FRAC) >= tile * STREAM_TILES;
			const bool sinks = stream->width < KARST_STREAM && karst(at, out.column.wet) > HALF;
			// (its water's height is the land's kind, a surface: a level is a node's, its surface half a block over)
			const int64_t bed = std::clamp<int64_t>(stream->bed, INT32_MIN / 2, INT32_MAX / 2) - HALF;
			const WaterTop top = waterTop(bed);
			const int32_t level = top.node;
			if (shown && !sinks && level > 1) {
				out.water = level;
				out.water_part = top.part;
				out.surface = bed + ONE;
				out.stream = true;
				out.brim = stream->freeboard;
				out.atMost(level - 1 - (top.part < 16)); // (a block deep at least)
				out.kind = Water::River;
			}
		}
	// sinkholes in a limestone platform's dry ground
	if (out.kind == Water::None && out.terrain > 1)
		out.setFine(std::max(16 + 8, out.fine() - 16 * dolines(at, karst(at, out.column.wet))));
	// Landforms: where water has left the ground. Marsh and floodplain only
	// over what grows (the biome's climate kept beneath: a cold marsh is
	// still not a jungle's); a pan whatever (it's low, often by the sea's level).
	if (m_code.processes.life && out.kind == Water::None) {
		const bool grown = grows(out.column.biome);
		// a pan's floor: the ground under where its water stood, so its edge
		// runs round the basin's own hollows and spurs, not the cells'
		// triangles (as a lake's shore, a cell past its outline at most)
		bool pan = false;
		if (!g.pan.empty()) {
			const Sphere::Spot spot = sphere.spot(at.dir());
			int32_t stood = INT32_MIN;
			fix mask = 0; // how much of a pan's this is
			for (int k = 0; k < 3; k++)
				mask += g.pan[spot.cells[k]] ? spot.weights[k] : 0;
			for (int32_t i : spot.cells) {
				if (g.pan[i])
					stood = std::max(stood, waterBlocks(g.lake_level[i]));
				for (const int32_t *p = sphere.neighboursBegin(i); p != sphere.neighboursEnd(i); p++)
					if (g.pan[*p])
						stood = std::max(stood, waterBlocks(g.lake_level[*p]));
			}
			if (stood != INT32_MIN) {
				// its floor's flat: what stood over the water's level is worn
				// down to it, less toward the pan's edge, where the land rises
				out.setFine(std::min(out.fine(), stood * 16 + 8 + (mul(ONE - smooth(mask), toFix(PAN_EDGE)) >> (FRAC - 4))));
				pan = out.terrain <= stood + roundInt(fbm(at, m_code.seed_hash + MARSH_POOLS + 2, m_meander * 8, 3, HALF) * 2);
			}
		}
		const int32_t over_water = best_gap == INT64_MAX ? INT32_MAX : out.terrain - best_level;
		const bool by_river = best_flow >= FLOODPLAIN_FLOW && best_gap < best_half * FLOODPLAIN_WIDTHS;
		// marsh: low, wet ground built of silt (a delta, a coast's flats), or
		// the lowest of a floodplain, its backswamps, in patches
		const bool lowland = out.terrain <= MARSH_TOP && alluvium(between(g.sediment, at.dir())) > MARSH_SILT + fbm(at, m_code.seed_hash + MARSH_POOLS + 3, m_meander * 4, 3, HALF) / 6;
		const bool backswamp = by_river && over_water <= 1 && fbm(at, m_code.seed_hash + MARSH_POOLS + 1, m_meander * 4, 3, HALF) > 0;
		if (pan) {
			// a closed basin's floor, where its water stood and dried: salt
			out.column.biome = Biome::SaltFlat;
		} else if (grown && (lowland || backswamp) && out.column.wet > MARSH_WET && out.column.heat > MARSH_COLD) {
			// standing water in pools between the reeds
			out.column.biome = Biome::Marsh;
			if (fbm(at, m_code.seed_hash + MARSH_POOLS, m_meander * 16, 3, HALF) > ratio(8, 100)) {
				out.water = out.terrain;
				out.setLevel(out.terrain - 1);
				out.kind = Water::Lake;
			}
		} else if (grown && by_river && over_water <= FLOODPLAIN_RISE) {
			// the low ground a big river spreads over in flood, and leaves silt on
			out.column.biome = Biome::Floodplain;
		}
	}

	delta(at, out, true);

	// a bank or a lake's rim raised over the sea's level: dry ground, not sea
	if (out.kind == Water::Sea && out.terrain >= out.water)
		out.kind = Water::None;
	// a dune a river, lake or the sea cut down since is wet sand, not a dune;
	// one a river's banks grew over is held under their ground
	if (out.kind != Water::None || (out.column.biome != Biome::Desert && out.column.biome != Biome::Beach))
		out.dune = 0;
	return out;
}

} // namespace terragen
