// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/base/irrlichttypes_bloated.h"
#include "library/geometry/shape/shape.h"
#include "src/server/world/run/ground/rises.h"
#include "src/shared/map/block/mapnode.h"
#include <array>
#include <memory>
#include "library/matter/fill/fill.h"
#include <optional>

class Map;
class MapBlock;

namespace blocks {

/*
	The blocks round a block, held as they are, for a worker to read in the
	map's place (sprint 132: the map is the main thread's): each block
	grabbed (never let go while it's read), its cut shapes held (a change
	after is made on a copy), its rises and fills copied. Taken and let go on
	the main thread (a block's count isn't atomic); read on any. Reaches a
	block each way, and two up and down: a plant's light up its crown, the
	ground under it and the columns round that. Plants read it (sprint 132),
	and flat water (133). Its nodes are read from the block itself: a node set
	while it's read is seen or not, never freed under it (MapBlock::takeContents).
*/
class Around
{
public:
	static Around of(Map &map, v3s16 block);
	Around(Around &&o) noexcept;
	Around &operator=(Around &&o) = delete;
	Around(const Around &) = delete;
	~Around();

	// The node at p (absolute); ignore past what's held, or where no block is
	MapNode node(v3s16 p) const;
	// Its cut shape (none: whole, or not cut)
	const shape::Shape *shape(v3s16 p) const;
	// Where its natural ground stands (ground::Rises)
	std::optional<int> rise(v3s16 p) const;
	// Its liquid (none: dry, or past what's held)
	const fill::Fill *fill(v3s16 p) const;

private:
	static constexpr s16 SIDE = 1, UP = 2;
	static constexpr int COUNT = (2 * SIDE + 1) * (2 * SIDE + 1) * (2 * UP + 1);
	explicit Around(v3s16 low) : m_low(low) {}
	int indexOf(v3s16 block) const; // −1 past what's held

	v3s16 m_low; // the lowest block held
	std::array<MapBlock *, COUNT> m_blocks{};
	std::array<std::shared_ptr<const shape::Shapes::Map>, COUNT> m_shapes{};
	std::array<ground::Rises, COUNT> m_rises{};
	std::array<fill::Fills, COUNT> m_fills{};
};

} // namespace blocks
