// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/base/irrlichttypes_bloated.h"
#include "library/geometry/shape/shape.h"
#include "src/server/world/run/ground/rises.h"
#include "src/shared/map/block/mapnode.h"
#include <array>
#include <memory>
#include <optional>

class Map;
class MapBlock;

namespace plants {

/*
	The blocks round a block, held as they are, for a worker to read in the
	map's place (sprint 132: the map is the main thread's): each block
	grabbed (never let go while it's read), its cut shapes held (a change
	after is made on a copy), its rises copied. Taken and let go on the main
	thread (a block's count isn't atomic); read on any. Reaches a block each
	way, and two up and down: a plant's light up its crown, the ground under
	it and the columns round that.
*/
class Blocks
{
public:
	static Blocks around(Map &map, v3s16 block);
	Blocks(Blocks &&o) noexcept;
	Blocks &operator=(Blocks &&o) = delete;
	Blocks(const Blocks &) = delete;
	~Blocks();

	// The node at p (absolute); ignore past what's held, or where no block is
	MapNode node(v3s16 p) const;
	// Its cut shape (none: whole, or not cut)
	const shape::Shape *shape(v3s16 p) const;
	// Where its natural ground stands (ground::Rises)
	std::optional<int> rise(v3s16 p) const;

private:
	static constexpr s16 SIDE = 1, UP = 2;
	static constexpr int COUNT = (2 * SIDE + 1) * (2 * SIDE + 1) * (2 * UP + 1);
	explicit Blocks(v3s16 low) : m_low(low) {}
	int indexOf(v3s16 block) const; // −1 past what's held

	v3s16 m_low; // the lowest block held
	std::array<MapBlock *, COUNT> m_blocks{};
	std::array<std::shared_ptr<const shape::Shapes::Map>, COUNT> m_shapes{};
	std::array<ground::Rises, COUNT> m_rises{};
};

} // namespace plants
