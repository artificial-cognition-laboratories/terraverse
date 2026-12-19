// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/blocks/around.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/map/block/mapblock.h"

namespace blocks {

Around Around::of(Map &map, v3s16 block)
{
	return box(map, block - v3s16(SIDE, UP, SIDE), block + v3s16(SIDE, UP, SIDE));
}

Around Around::box(Map &map, v3s16 low, v3s16 high)
{
	Around out(low, high - low + v3s16(1, 1, 1));
	for (s16 y = low.Y; y <= high.Y; y++)
		for (s16 z = low.Z; z <= high.Z; z++)
			for (s16 x = low.X; x <= high.X; x++) {
				const v3s16 at(x, y, z);
				MapBlock *b = map.getBlockNoCreateNoEx(at);
				if (!b)
					continue;
				const int i = out.indexOf(at);
				b->refGrab();
				out.m_blocks[i] = b;
				if (!b->m_shapes.empty())
					out.m_shapes[i] = b->m_shapes.held();
				out.m_rises[i] = b->m_rises;
				if (!b->m_fills.empty())
					out.m_fills[i] = b->m_fills;
			}
	return out;
}

Around::Around(v3s16 low, v3s16 size) :
	m_low(low), m_size(size)
{
	const size_t n = (size_t)size.X * size.Y * size.Z;
	m_blocks.assign(n, nullptr);
	m_shapes.resize(n);
	m_rises.resize(n);
	m_fills.resize(n);
}

Around::Around(Around &&o) noexcept :
	m_low(o.m_low), m_size(o.m_size), m_blocks(std::move(o.m_blocks)), m_shapes(std::move(o.m_shapes)),
	m_rises(std::move(o.m_rises)), m_fills(std::move(o.m_fills))
{
	o.m_blocks.clear();
}

Around::~Around()
{
	for (MapBlock *b : m_blocks)
		if (b)
			b->refDrop();
}

void Around::shed()
{
	std::vector<std::shared_ptr<const shape::Shapes::Map>>().swap(m_shapes);
	std::vector<ground::Rises>().swap(m_rises);
	std::vector<fill::Fills>().swap(m_fills);
}

int Around::indexOf(v3s16 block) const
{
	const v3s16 d = block - m_low;
	if (d.X < 0 || d.X >= m_size.X || d.Z < 0 || d.Z >= m_size.Z || d.Y < 0 || d.Y >= m_size.Y)
		return -1;
	return (d.Y * m_size.Z + d.Z) * m_size.X + d.X;
}

MapNode Around::node(v3s16 p) const
{
	const v3s16 bp = getNodeBlockPos(p);
	const int i = indexOf(bp);
	if (i < 0 || !m_blocks[i])
		return MapNode(CONTENT_IGNORE);
	return m_blocks[i]->getNodeNoCheck(p - bp * MAP_BLOCKSIZE);
}

const shape::Shape *Around::shape(v3s16 p) const
{
	const v3s16 bp = getNodeBlockPos(p);
	const int i = indexOf(bp);
	if (i < 0 || !m_shapes[i])
		return nullptr;
	const auto it = m_shapes[i]->find(shape::Shapes::keyOf(p - bp * MAP_BLOCKSIZE));
	return it == m_shapes[i]->end() ? nullptr : &it->second;
}

std::optional<int> Around::rise(v3s16 p) const
{
	const v3s16 bp = getNodeBlockPos(p);
	const int i = indexOf(bp);
	if (i < 0 || !m_blocks[i])
		return std::nullopt;
	return m_rises[i].get(p - bp * MAP_BLOCKSIZE);
}

const fill::Fill *Around::fill(v3s16 p) const
{
	const v3s16 bp = getNodeBlockPos(p);
	const int i = indexOf(bp);
	if (i < 0)
		return nullptr;
	return m_fills[i].get(p - bp * MAP_BLOCKSIZE);
}

} // namespace blocks
