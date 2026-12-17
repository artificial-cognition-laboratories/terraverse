// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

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


fix World::surface(fix e, const Place &d) const
{
	const stages::Timer timer(stages::Stage::Surface);
	// The coast follows the land between cell centres, which alone would
	// draw it in the cells' straight edges: it wanders by noise about a cell
	// long (a few blocks of height, so flat coasts wander far, cliffs not).
	fix shore = fbm(d, m_code.seed_hash + SHORE, m_meander, 5, HALF);
	// (the amplifier's land stands on the grid's surface smooth between
	// cells: read straight between them, its facets showed)
	const Amplifier::Field field = m_amplifier ? m_amplifier->field(d, t_least > 0 ? blocksFine(t_least) : 0) : Amplifier::Field{};
	fix base = mul(m_amplifier ? field.base : e, m_height) + shore * 3;
	// Bays and headlands. A rocky coast is ragged (coves, points, drowned
	// valleys: Cornwall, Brittany, Maine), a sandy one smooth and straight
	// (the sand fills its bays): near the sea, the land's height is read a
	// way off, by noise from a cell down to a sixteenth of one, as far as the
	// rock is hard. Then the soft beds between harder ones are worn back a
	// little further (beds: harder and softer rock come and go along a coast).
	// (over the sea, only its shallows: the deep floor is no coast)
	const tuning::Parts &parts = m_code.tuning->parts; // (each on but in the lab's views)
	const fix inshore = base < 0 ? div(-base, toFix(COAST_REACH)) : div(base, toFix(COAST_REACH * 3));
	if (parts.coast && m_code.processes.water && inshore < ONE) {
		const Sphere &sphere = gridSphere();
		const Sphere::Spot spot = sphere.spot(d.dir());
		// how much of the cells' neighbourhood is sea, between the cells: a low
		// plain far inland isn't a coast
		fix coast = 0;
		for (int k = 0; k < 3; k++) {
			const int32_t c = spot.cells[k];
			int sea = m_grid->base[c] < 0, all = 1;
			for (const int32_t *p = sphere.neighboursBegin(c); p != sphere.neighboursEnd(c); p++, all++)
				sea += m_grid->base[*p] < 0;
			coast += mul(spot.weights[k], (fix)std::min<int64_t>(ONE, (int64_t)sea * 2 * ONE / all));
		}
		const fix hard = hardness(d.dir());
		const fix weight = mul(coast, ONE - smooth(inshore));
		if (weight > 0) {
			const fix reach = mul(mul(COAST_WARP, sphere.spacing()), ratio(25, 100) + mul(hard, ratio(75, 100)));
			const Dir at = d.dir();
			Dir w{};
			fix *const parts[3] = { &w.x, &w.y, &w.z };
			const fix along[3] = { at.x, at.y, at.z };
			for (int k = 0; k < 3; k++)
				*parts[k] = along[k] + mul(reach, clamp(fbm(d, m_code.seed_hash + SHORE + 3 + (uint32_t)k, m_meander, 4, ratio(55, 100)) * 3, -ONE, ONE)); // (an fbm swings a third of its range)
			fix ew = between(m_grid->base, w);
			if (ew >= 0)
				ew = std::max<fix>(ew + between(m_grid->worn, w), 0);
			base = lerp(base, mul(ew, m_height) + shore * 3, weight);
		}
		const fix beds = hard + fbm(d, m_code.seed_hash + SHORE + 2, m_meander * 2, 3, HALF) - HALF;
		const fix near = mul(ONE - smooth(clamp(div(std::abs(base), toFix(COAST_REACH)), 0, ONE)), coast);
		base += mul(mul(clamp(beds * 2, -ONE, ONE), toFix(COAST_RELIEF)), near);
	}
	const fix belt = between(m_grid->tectonics.belt, d);
	const fix range = clamp(div(belt - ratio(18, 100), ratio(62, 100)), 0, ONE);
	// Where water wears the land: its valleys cut from its streams, from the
	// grid's smooth surface, the erosion filter's ruggedness up their sides
	// (never to the sea)
	if (m_streams && base > 0) {
		const Streams::Read &read = streamsAt(d, base);
		// (the filter's ruggedness up the hillsides, none on a valley's floor:
		// a stream's bed is the streams' own)
		const fix up = smooth((read.hillside + ONE) / 2);
		// (and none under a stream's water: its bed is its own, which the
		// filter dug under on ground steep enough, sprint 120)
		const int64_t width = t_least > 0 ? blocksFine(t_least) : 0;
		const int64_t fine = parts.gullies && up > 0 && read.level < 0 && width <= m_amplifier->coarsest() ? mulShift(m_amplifier->relief(d, field), up, FRAC) : 0;
		// and the landforms its setting, rock and climate make (the catalogue's), off the streams
		const int64_t form = parts.landforms && read.level < 0 ? m_landforms->height({ d, e, hardness(d.dir()), t_least > 0 ? blocksFine(t_least) : 0 }) : 0;
		const int64_t land = (parts.streams ? read.land : (int64_t)base) + std::clamp<int64_t>(fine, -base / 2, INT32_MAX / 2) + form;
		return std::max(toFix(1), (fix)std::clamp<int64_t>(land, INT32_MIN / 2, INT32_MAX / 2));
	}
	// The sea floor and a dry body's land: noise, fading to nothing at the
	// waterline (never more than half the height over or under it), so it
	// never flips land and sea column by column
	// (rougher where ranges are rising and with the Roughness setting;
	// gentler under the sea)
	fix detail;
	if (base < 0) {
		// the sea floor's, read through a warp half its coarsest lattice deep:
		// value noise alone shows its lattice as squares
		const int64_t by = PLACE_ONE / std::max(1, m_meander) / 2;
		const Place w = placeOf((int64_t)d.x + mulShift(fbm(d, m_code.seed_hash + DETAIL + 1, m_meander * 2, 2, HALF), by, FRAC),
				(int64_t)d.y + mulShift(fbm(d, m_code.seed_hash + DETAIL + 2, m_meander * 2, 2, HALF), by, FRAC),
				(int64_t)d.z + mulShift(fbm(d, m_code.seed_hash + DETAIL + 3, m_meander * 2, 2, HALF), by, FRAC));
		detail = detailNoise(w, m_code.seed_hash + DETAIL, m_meander, m_detail_octaves, range, m_code.tuning->detail.persistence);
	} else {
		detail = detailNoise(d, m_code.seed_hash + DETAIL, m_meander, m_detail_octaves, range, m_code.tuning->detail.persistence);
	}
	fix rugged = mul(ratio(1, 10) + mul(range, ratio(9, 10)), HALF + m_code.roughness);
	// a shield's worn smooth: gently rolling, not a plain's hummocks
	rugged = mul(rugged, ONE - mul(between(m_grid->tectonics.stable, d), SHIELD_SMOOTH));
	// (a dry body has no waterline: all of it as gentle as the low ground)
	if (base < 0 || !m_code.processes.water)
		rugged = rugged * 2 / 5;
	// lava set level: the maria are smooth plains (deeper than 125 m, a tenth)
	const fix lava = clamp(div(between(m_grid->mare, d), ratio(1, 40)), 0, ONE);
	rugged = mul(rugged, ONE - mul(lava, ratio(9, 10)));
	// a high plain's a plain
	rugged = mul(rugged, ONE - mul(between(m_grid->tectonics.plateau, d), ratio(85, 100)));
	fix amplitude = parts.detail ? mul(m_detail, rugged) : 0;
	if (m_code.processes.water)
		amplitude = std::min<fix>(amplitude, std::abs(base) / 2);
	return base + mul(detail, amplitude);
}

} // namespace terragen
