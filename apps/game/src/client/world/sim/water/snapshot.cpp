// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/sim/water/snapshot.h"
#include "src/client/world/sim/water/faces.h"
#include "src/client/world/sim/water/grid.h"
#include "src/client/render/map/clientmap.h"

namespace liquids {

Snapshot::Snapshot(Opts o) :
	// (the blocks round it: one each way, two up and down, as blocks::Around::of)
	m_region({ /*map*/ o.map, /*held*/ o.held, /*low*/ o.blockpos - v3s16(1, 2, 1), /*high*/ o.blockpos + v3s16(1, 2, 1) })
{
	const v3s16 base = o.blockpos * MAP_BLOCKSIZE;
	auto own = [&](v3s16 p) {
		if (o.grid.owns(p))
			m_owned.insert(p);
	};
	for (const auto &[k, s] : o.nodes) {
		const v3s16 p = base + keys::rel(k);
		own(p);
		for (v3s16 d : SIDES)
			own(p + d);
	}
}

} // namespace liquids
