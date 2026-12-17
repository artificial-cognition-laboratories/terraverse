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


World::Volcanic World::volcanic(const Place &at, fix wet) const
{
	const stages::Timer timer(stages::Stage::Volcanic);
	const Grid &g = *m_grid;
	Volcanic out;
	const int64_t tile = t_least > 0 ? blocksFine(t_least) : 0;
	int32_t i = cell(at);
	for (uint32_t k = g.volcano_start[i]; k < g.volcano_start[i + 1]; k++) {
		const Volcano &vo = g.volcanoes[g.volcano_list[k]];
		int64_t far = blocksFine(chord(at, Place(vo.at))); // blocks, fixed
		// (a patera's rim is a broken outline, never a circle)
		if (vo.kind == VolcanoKind::Patera && far < 2 * (int64_t)toFix(vo.radius))
			far = mulShift(far, ONE + fbm(at, m_code.seed_hash + PATERA + g.volcano_list[k], m_meander / 2, 3, HALF) / 4, FRAC);
		if (far >= toFix(vo.radius)) {
			if (floods(vo) && far < lavaReach(vo) * ONE) {
				// its plains: lobes of lava run out along the way from the
				// vent (a noise read by that way, and a finer one here),
				// thinning to their ends
				const Place v(vo.at);
				const Dir way = normalise((int64_t)at.x - v.x, (int64_t)at.y - v.y, (int64_t)at.z - v.z);
				const fix lobe = fbm(way, m_code.seed_hash + LAVA_PLAINS + g.volcano_list[k], PLAINS_LOBES, 2, HALF) * 2
						+ fbm(at, m_code.seed_hash + LAVA_PLAINS, m_meander * 4, 2, HALF) / 2;
				const fix reach = (fix)(((far >> FRAC) - vo.radius) * ONE / std::max<int64_t>(1, lavaReach(vo) - vo.radius));
				const fix thick = mul(smooth(clamp(lobe * 4, 0, ONE)), ONE - smooth(reach));
				const int32_t plain = floorInt(mul(thick, toFix(std::max(PLAINS_THIN, std::min(PLAINS_THICK, vo.height / 4)))) * (vo.age == 0 ? 2 : 1) / 2);
				if (plain > out.plain) {
					out.plain = plain;
					out.fresh = vo.age == 0;
				}
			}
			continue;
		}
		const fix d = (fix)far; // within its slopes: fits
		fix t = ONE - d / vo.radius;
		int32_t cone = floorInt(mul(toFix(vo.height), coneProfile(vo.kind, t)));
		if (d < toFix(vo.crater)) {
			fix r = div(d, toFix(vo.crater));
			fix rim_t = ONE - div(toFix(vo.crater), toFix(vo.radius));
			int32_t rim = floorInt(mul(toFix(vo.height), coneProfile(vo.kind, rim_t)));
			// a caldera: flat, then its wall; a crater: a bowl
			const fix fall = vo.caldera ? ONE - smooth(clamp(div(r - (ONE - CALDERA_WALL), CALDERA_WALL), 0, ONE)) : ONE - mul(r, r);
			// built from the vent's ground, so the rim is level and a lava lake sits flat in it
			out.floor = std::max(out.floor, vo.base + rim - floorInt(mul(toFix(vo.depth), fall)));
			if (vo.active)
				out.lava = std::max(out.lava, vo.base + rim - vo.depth / 2);
			// a quiet crater where it rains fills to under its rim (Crater
			// Lake, the maars'): to POOL_UNDER of its depth down
			else if (wet > POOL_WET && vo.depth >= POOL_LEAST)
				out.pool = std::max(out.pool, vo.base + rim - floorInt(mul(toFix(vo.depth), POOL_UNDER)));
			continue;
		}
		// the ravines: a noise read by which way the place lies from the vent
		// alone, so it's the same all down a line from the summit
		const int32_t round = std::max(6, (int32_t)((int64_t)vo.radius * 3 / RAVINES_BLOCKS));
		if (vo.kind != VolcanoKind::Giant && vo.kind != VolcanoKind::Patera && tile * round < toFix(vo.radius)) {
			const Place v(vo.at);
			const Dir way = normalise((int64_t)at.x - v.x, (int64_t)at.y - v.y, (int64_t)at.z - v.z);
			const fix n = std::abs(fbm(way, m_code.seed_hash + RAVINES + g.volcano_list[k], round, 2, HALF));
			const fix in = std::max<fix>(0, ONE - div(n, RAVINE_WIDE));
			const fix worn = ratio(1, 4) + vo.age * ratio(1, 4);
			const fix below_top = std::min<fix>(ONE, (ONE - t) * 4); // none at the summit
			cone -= floorInt(mul(toFix(cone), mul(mul(RAVINE_DEPTH, worn), mul(below_top, smooth(in)))));
		}
		out.raise = std::max(out.raise, cone);
	}
	return out;
}

} // namespace terragen
