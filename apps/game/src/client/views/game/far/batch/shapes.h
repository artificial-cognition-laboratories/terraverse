// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/platform/util/data/spans.h"
#include <irrTypes.h>
#include <cstddef>

namespace far {

/*
	Every far tile's shape in one storage buffer (2026-12-23): its texels (RGBA32F, as tiles/boxes.h lays them) a range
	of it each, so the far view's tiles are drawn in a few calls rather than a texture bound each (far_tiles.glsl reads
	them, the tile's record saying where its range starts). Where the driver has sparse buffers (ARB_sparse_buffer), a
	range is reserved once and backed a step at a time as it fills, never copied (doubling, with its contents copied on
	the card, took up to 24 ms a step headless, and is the likeliest cause of installs of 40–270 ms in a game); else it
	grows twice as long when what's put doesn't fit. A range given back is taken again first. Main thread only: it
	calls GL.
*/
class Shapes
{
public:
	struct Range
	{
		u32 first = 0, count = 0; // texels
	};
	Shapes();
	~Shapes();
	Shapes(const Shapes &) = delete;
	Shapes &operator=(const Shapes &) = delete;

	// `count` texels (four floats each) put on the card
	Range put(const float *texels, u32 count);
	void give(const Range &range);
	u32 buffer() const { return m_buffer; }
	// the buffer as a buffer texture (RGBA32F): read by texelFetch, through the texture cache, as each tile's own
	// texture was (a storage buffer's reads were ~12% more of the far view's GPU time: the crowns' shadows read it often)
	u32 texture() const { return m_texture; }
	// what it holds on the card, and what of that is in use
	size_t bytes() const { return (size_t)m_capacity * TEXEL; }
	size_t used() const { return (size_t)m_spans.taken() * TEXEL; }

private:
	static constexpr size_t TEXEL = 16;
public:
	// the texture unit the far shaders read it from (farShapes): past every material's (Irrlicht's use 0..5)
	static constexpr unsigned UNIT = 7;
private:
	static constexpr u32 FIRST = 1u << 20; // texels: 16 MB, about a hundred tiles' shapes
	static constexpr u32 RESERVED = 1u << 26; // texels, sparse: 1 GB of address, backed as it fills
	static constexpr size_t STEP = 32u << 20; // bytes backed at a time, sparse
	void grow(u32 capacity);
	void commit(u32 capacity); // sparse: backed up to `capacity` texels at least
	void bind();               // the texture made over the buffer

	size_t m_page = 0; // the sparse page size; 0: not sparse
	u32 m_buffer = 0;
	u32 m_texture = 0;
	u32 m_capacity = 0;
	Spans m_spans;
};

} // namespace far
