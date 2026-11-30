// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "Common.h"
#include "IVideoDriver.h"
#include <map>
#include <optional>

namespace video
{

// Spans of a store taken and given back: first fit, neighbours joined when given back.
class NearSpans
{
public:
	explicit NearSpans(u32 capacity);
	// where `count` was taken, or nothing if no free span holds it
	std::optional<u32> take(u32 count);
	void give(u32 at, u32 count);
	// the store made `capacity` long (only longer): its new end free
	void grow(u32 capacity);
	u32 capacity() const { return m_capacity; }
	u32 used() const { return m_used; }

private:
	std::map<u32, u32> m_free; // start → length
	u32 m_capacity = 0;
	u32 m_used = 0;
};

// The blocks' meshes on the card, in one vertex buffer and one index buffer, so a frame's can be drawn in one call
// (IVideoDriver::putNear, drawNear). Each grows, twice as long, when what's put doesn't fit (its contents copied
// on the card).
class NearArena
{
public:
	NearArena();
	~NearArena();
	NearArena(const NearArena &) = delete;
	NearArena &operator=(const NearArena &) = delete;

	IVideoDriver::SNearRange put(const S3DVertexNear *vertices, u32 vertexCount, const u16 *indices, u32 indexCount);
	void free(const IVideoDriver::SNearRange &range);
	GLuint vertices() const { return m_vertices; }
	GLuint indices() const { return m_indices; }
	IVideoDriver::SNearHeld held() const;

private:
	// a span taken from `spans`, the buffer grown till it fits
	u32 take(NearSpans &spans, GLuint &buffer, u32 count, u32 stride);

	GLuint m_vertices = 0, m_indices = 0;
	NearSpans m_vertex_spans, m_index_spans;
};

} // namespace video
