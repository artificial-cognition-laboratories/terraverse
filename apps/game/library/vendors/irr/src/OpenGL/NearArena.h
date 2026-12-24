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
// (IVideoDriver::putNear, drawNear). Where the driver has sparse buffers (ARB_sparse_buffer) each is a long range
// reserved once and backed a few pages at a time as it fills: nothing is ever copied (Terraverse, sprint 139: a
// doubling copied on the card was a 37–45 ms frame at a gigabyte). Otherwise each grows twice as long when what's put
// doesn't fit, its contents copied on the card.
// Terraverse (2026-12-23): of any vertex, `stride` bytes each (the near world's S3DVertexNear; the far view's
// S3DVertexPacked: IVideoDriver::putFar)
class NearArena
{
public:
	enum class Storage { Sparse, Doubling };
	NearArena(Storage storage, u32 stride);
	~NearArena();
	NearArena(const NearArena &) = delete;
	NearArena &operator=(const NearArena &) = delete;

	IVideoDriver::SNearRange put(const void *vertices, u32 vertexCount, const u16 *indices, u32 indexCount);
	void free(const IVideoDriver::SNearRange &range);
	// part of a range written (put with null data: its room only)
	void write(const IVideoDriver::SNearRange &range, u32 vertexFrom, const void *vertices, u32 vertexCount,
			u32 indexFrom, const u16 *indices, u32 indexCount);
	GLuint vertices() const { return m_vertices; }
	GLuint indices() const { return m_indices; }
	IVideoDriver::SNearHeld held() const;

private:
	// a span taken from `spans`, the buffer grown till it fits
	u32 take(NearSpans &spans, GLuint &buffer, size_t &committed, u32 count, u32 stride);
	// sparse: so many more bytes of the reserved range backed (a whole number of pages), its spans grown to it
	void commit(NearSpans &spans, GLuint buffer, size_t &committed, u32 stride);

	Storage m_storage;
	u32 m_stride; // a vertex's bytes
	size_t m_page = 0; // sparse: the driver's page (bytes)
	size_t m_vertices_committed = 0, m_indices_committed = 0; // sparse: bytes backed
	GLuint m_vertices = 0, m_indices = 0;
	NearSpans m_vertex_spans, m_index_spans;
};

} // namespace video
