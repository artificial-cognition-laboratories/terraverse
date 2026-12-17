// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/derive/voxels.h"
#include "library/universe/worlds/gen/flora/floragen/src/common/maths.h"
#include <map>

namespace flora {

// A plant's voxels as they're laid: where two fall on one voxel, the part that shows through wins (PARTS' rank).
class Canvas
{
public:
	explicit Canvas(int32_t grain) { m_plant.grain = grain; }
	void set(int32_t x, int32_t y, int32_t z, Part part, uint8_t size = 16)
	{
		if (y < 0 || y > 4000 || x < -4000 || x > 4000 || z < -4000 || z > 4000)
			return;
		const uint64_t key = ((uint64_t)y << 32) | ((uint64_t)(z + 4096) << 16) | (uint64_t)(x + 4096);
		const auto found = m_cells.find(key);
		if (found == m_cells.end())
			m_cells.emplace(key, std::make_pair(part, size));
		else if (info(part).rank > info(found->second.first).rank || (part == found->second.first && size > found->second.second))
			found->second = { part, size };
	}
	void set(V at, Part part, uint8_t size = 16) { set(roundInt(at.x), roundInt(at.y), roundInt(at.z), part, size); }
	// Sorted by y, z, x, as the keys are.
	Plant finish()
	{
		for (const auto &[key, cell] : m_cells) {
			const int32_t x = (int32_t)(key & 0xffff) - 4096, z = (int32_t)((key >> 16) & 0xffff) - 4096, y = (int32_t)(key >> 32);
			m_plant.voxels.push_back({ (int16_t)x, (int16_t)y, (int16_t)z, cell.first, cell.second });
			m_plant.count[(int)cell.first]++;
			m_plant.reach = std::max({ m_plant.reach, x < 0 ? -x : x, z < 0 ? -z : z });
			m_plant.top = std::max(m_plant.top, y);
		}
		return std::move(m_plant);
	}

private:
	Plant m_plant;
	std::map<uint64_t, std::pair<Part, uint8_t>> m_cells;
};

} // namespace flora
