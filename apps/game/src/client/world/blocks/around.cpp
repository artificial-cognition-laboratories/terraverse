// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/blocks/around.h"
#include "src/shared/map/map.h"
#include "src/shared/map/block/mapblock.h"

namespace blocks {

Around Around::of(Map &map, v3s16 block)
{
	Around out(block - v3s16(SIDE, UP, SIDE));
	for (int i = 0; i < COUNT; i++) {
		const v3s16 at = out.m_low + v3s16(i % 3, i / 9, (i / 3) % 3);
		MapBlock *b = map.getBlockNoCreateNoEx(at);
		if (!b)
			continue;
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

Around::Around(Around &&o) noexcept : m_low(o.m_low), m_blocks(o.m_blocks), m_shapes(std::move(o.m_shapes)), m_rises(std::move(o.m_rises)), m_fills(std::move(o.m_fills))
{
	o.m_blocks.fill(nullptr);
}

Around::~Around()
{
	for (MapBlock *b : m_blocks)
		if (b)
			b->refDrop();
}

int Around::indexOf(v3s16 block) const
{
	const v3s16 d = block - m_low;
	if (d.X < 0 || d.X > 2 * SIDE || d.Z < 0 || d.Z > 2 * SIDE || d.Y < 0 || d.Y > 2 * UP)
		return -1;
	return d.Y * 9 + d.Z * 3 + d.X;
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
