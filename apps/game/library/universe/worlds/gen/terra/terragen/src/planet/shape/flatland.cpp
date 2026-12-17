// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/terragen/src/planet/shape/flatland.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/shape/drainage.h"
#include <cstdint>

namespace terragen::flatland {

void lay(Grid &g)
{
	g.sea_offset = 0;
	g.base.assign(g.base.size(), LEVEL);
}

void still(Grid &g, const std::vector<fix> &rain)
{
	const size_t n = g.base.size();
	g.eroded = g.base;
	g.worn.assign(n, 0);
	g.sediment.assign(n, 0);
	g.placer.assign(n, 0);
	g.filled = g.eroded;
	g.lake.assign(n, 0);
	g.pan.assign(n, 0);
	g.lake_level.assign(n, 0);
	// (nowhere's lower: each cell is its own pit, and keeps its own rain)
	g.receiver = receivers(g.filled);
	const std::vector<int32_t> order = upstreamOrder(g.receiver);
	g.drained = accumulate(g.receiver, order, rain);
	g.runoff = g.drained;
	g.discharge = g.drained;
	g.river_threshold = g.stream_threshold = INT64_MAX;
}

} // namespace terragen::flatland
