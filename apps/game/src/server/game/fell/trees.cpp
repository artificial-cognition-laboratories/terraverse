// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/game/fell/trees.h"

#include "src/server/world/generate/place/terra_flora.h"
#include "src/shared/map/block/mapblock.h"
#include "src/shared/map/map.h"
#include <cstdlib>

namespace fell {

const shape::Shape *Trees::Tree::grew(v3s16 p) const
{
	auto it = wood->find(p - foot);
	return it == wood->end() ? nullptr : &it->second;
}

std::optional<Trees::Tree> Trees::at(Map &map, v3s16 p)
{
	const v3s16 bp = getNodeBlockPos(p);
	std::optional<Tree> best;
	s32 nearest = 0;
	for (s16 by = bp.Y - 1; by <= bp.Y; by++)
		for (s16 bz = bp.Z - 1; bz <= bp.Z + 1; bz++)
			for (s16 bx = bp.X - 1; bx <= bp.X + 1; bx++) {
				MapBlock *block = map.getBlockNoCreateNoEx(v3s16(bx, by, bz));
				if (!block)
					continue;
				const v3s16 corner = v3s16(bx, by, bz) * MAP_BLOCKSIZE;
				block->m_sprigs.each([&](v3s16 rel, const sprig::Sprig &s) {
					const v3s16 foot = corner + rel;
					const s32 away = std::abs(foot.X - p.X) + std::abs(foot.Z - p.Z);
					if (!s.crown() || foot.Y > p.Y || (best && away >= nearest))
						return;
					const flora::Forest &f = forest(s.forest);
					const std::shared_ptr<const flora::Grown> grown = f.grown(s.id);
					const Key key{ s.forest, s.id, s.pose };
					auto kept = m_wood.find(key);
					if (kept == m_wood.end()) {
						if (m_wood.size() >= MOST_KEPT)
							m_wood.clear();
						auto made = std::make_shared<std::map<v3s16, shape::Shape>>();
						for (const auto &[n, shape] : terra::woodShapes(*grown, v3s16(0, 0, 0), s))
							made->emplace(n, shape);
						kept = m_wood.emplace(key, std::move(made)).first;
					}
					if (!kept->second->count(p - foot))
						return;
					best = Tree{ foot, s, grown, kept->second, flora::colourOf(flora::Part::Wood, f.traitsOf(s.id).colours) };
					nearest = away;
				});
			}
	return best;
}

const flora::Forest &Trees::forest(u32 seed)
{
	auto it = m_forests.find(seed);
	if (it == m_forests.end())
		it = m_forests.emplace(seed, std::make_unique<flora::Forest>(seed)).first;
	return *it->second;
}

} // namespace fell
