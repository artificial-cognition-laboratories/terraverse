// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/geometry/shape/shape.h"
#include "library/life/flora/forest/forest.h"
#include "library/life/sprig/sprig.h"
#include "library/base/irr_v3d.h"
#include <map>
#include <memory>
#include <optional>
#include <tuple>

class Map;

namespace fell {

/*
	The standing trees (sprint 152): which one a node of wood is part of. A tree is
	kept by the map as its crown's sprig at its foot (terra::Planting); its wood
	is grown again from that, as the generator cut it (terra::woodShapes), so
	what was chopped is known against what grew. Forests and grown wood are kept,
	by what makes them.
*/
class Trees
{
public:
	struct Tree
	{
		v3s16 foot;
		sprig::Sprig sprig;
		std::shared_ptr<const flora::Grown> grown;
		// its wood as it grew, by node from its foot
		std::shared_ptr<const std::map<v3s16, shape::Shape>> wood;
		u32 bark; // its wood's colour, 0xRRGGBB

		// As it grew at the node p (world), if it grew there.
		const shape::Shape *grew(v3s16 p) const;
	};

	// The tree the wood at p is part of, if it's a standing tree's: from the crowns' feet near it, up to a map
	// block below it (only reachable trunks are chopped). None where its blocks aren't loaded.
	std::optional<Tree> at(Map &map, v3s16 p);

private:
	const flora::Forest &forest(u32 seed);
	std::map<u32, std::unique_ptr<flora::Forest>> m_forests; // by its world's seed
	using Key = std::tuple<u32, u32, u8>; // forest, plant, pose
	std::map<Key, std::shared_ptr<const std::map<v3s16, shape::Shape>>> m_wood;
	static constexpr size_t MOST_KEPT = 256; // grown woods kept (each a few hundred nodes): past it, they're let go
};

} // namespace fell
