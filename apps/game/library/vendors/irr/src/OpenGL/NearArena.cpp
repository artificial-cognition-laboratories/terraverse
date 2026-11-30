// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "NearArena.h"

#include <mt_opengl.h>
#include <algorithm>
#include <stdexcept>

namespace video
{

namespace
{
// ~2 M vertices (56 MB) and ~4 M indices (8 MB) to begin: a few hundred blocks' meshes
constexpr u32 FIRST_VERTICES = 1u << 21, FIRST_INDICES = 1u << 22;
// sparse: the ranges reserved (~3.8 GB of vertices, 1 GB of indices: address space only, backed as used), and how
// much more is backed at a time (a few pages, the cost of one a frame unnoticed)
constexpr u32 RESERVED_VERTICES = 1u << 27, RESERVED_INDICES = 1u << 29;
constexpr size_t COMMIT_STEP = 32u << 20;
GLuint made(size_t bytes);
GLuint reserved(size_t bytes);
} // namespace

NearSpans::NearSpans(u32 capacity) :
		m_capacity(capacity)
{
	if (capacity)
		m_free[0] = capacity;
}

std::optional<u32> NearSpans::take(u32 count)
{
	for (auto it = m_free.begin(); it != m_free.end(); ++it) {
		if (it->second < count)
			continue;
		const u32 at = it->first, left = it->second - count;
		m_free.erase(it);
		if (left)
			m_free[at + count] = left;
		m_used += count;
		return at;
	}
	return std::nullopt;
}

void NearSpans::give(u32 at, u32 count)
{
	if (!count)
		return;
	if (at + count > m_capacity || count > m_used)
		throw std::logic_error("near arena: a span given back that was never taken");
	m_used -= count;
	auto next = m_free.lower_bound(at);
	if (next != m_free.end() && next->first < at + count)
		throw std::logic_error("near arena: a span given back twice");
	u32 start = at, length = count;
	if (next != m_free.begin()) {
		auto before = std::prev(next);
		if (before->first + before->second > at)
			throw std::logic_error("near arena: a span given back twice");
		if (before->first + before->second == at) {
			start = before->first;
			length += before->second;
			m_free.erase(before);
		}
	}
	if (next != m_free.end() && next->first == at + count) {
		length += next->second;
		m_free.erase(next);
	}
	m_free[start] = length;
}

void NearSpans::grow(u32 capacity)
{
	if (capacity <= m_capacity)
		return;
	const u32 added = capacity - m_capacity, at = m_capacity;
	m_capacity = capacity;
	m_used += added; // (given back below, joined to a free end)
	give(at, added);
}

NearArena::NearArena(Storage storage) :
		m_storage(storage),
		m_vertices(storage == Storage::Sparse ? reserved((size_t)RESERVED_VERTICES * sizeof(S3DVertexNear))
											  : made((size_t)FIRST_VERTICES * sizeof(S3DVertexNear))),
		m_indices(storage == Storage::Sparse ? reserved((size_t)RESERVED_INDICES * sizeof(u16))
											 : made((size_t)FIRST_INDICES * sizeof(u16))),
		m_vertex_spans(storage == Storage::Sparse ? 0 : FIRST_VERTICES),
		m_index_spans(storage == Storage::Sparse ? 0 : FIRST_INDICES)
{
	if (storage != Storage::Sparse)
		return;
	GLint page = 0;
	GL.GetIntegerv(GL.SPARSE_BUFFER_PAGE_SIZE, &page);
	if (page <= 0)
		throw std::runtime_error("near arena: the driver gave no sparse page size");
	m_page = (size_t)page;
	// (what a few hundred blocks' meshes need, backed at once)
	while (m_vertex_spans.capacity() < FIRST_VERTICES)
		commit(m_vertex_spans, m_vertices, m_vertices_committed, sizeof(S3DVertexNear));
	while (m_index_spans.capacity() < FIRST_INDICES)
		commit(m_index_spans, m_indices, m_indices_committed, sizeof(u16));
}

NearArena::~NearArena()
{
	GL.DeleteBuffers(1, &m_vertices);
	GL.DeleteBuffers(1, &m_indices);
}

IVideoDriver::SNearRange NearArena::put(const S3DVertexNear *vertices, u32 vertexCount, const u16 *indices, u32 indexCount)
{
	IVideoDriver::SNearRange r;
	r.vertices = vertexCount;
	r.indices = indexCount;
	r.vertex = take(m_vertex_spans, m_vertices, m_vertices_committed, vertexCount, sizeof(S3DVertexNear));
	r.index = take(m_index_spans, m_indices, m_indices_committed, indexCount, sizeof(u16));
	if (vertices || indices) // (none: its room only, written later: write)
		write(r, 0, vertices, vertices ? vertexCount : 0, 0, indices, indices ? indexCount : 0);
	return r;
}

void NearArena::write(const IVideoDriver::SNearRange &range, u32 vertexFrom, const S3DVertexNear *vertices,
		u32 vertexCount, u32 indexFrom, const u16 *indices, u32 indexCount)
{
	if (vertexFrom + vertexCount > range.vertices || indexFrom + indexCount > range.indices)
		throw std::logic_error("near arena: written past a range");
	if (vertexCount) {
		GL.BindBuffer(GL_COPY_WRITE_BUFFER, m_vertices);
		GL.BufferSubData(GL_COPY_WRITE_BUFFER, (GLintptr)(range.vertex + vertexFrom) * sizeof(S3DVertexNear),
				(GLsizeiptr)vertexCount * sizeof(S3DVertexNear), vertices);
	}
	if (indexCount) {
		GL.BindBuffer(GL_COPY_WRITE_BUFFER, m_indices);
		GL.BufferSubData(GL_COPY_WRITE_BUFFER, (GLintptr)(range.index + indexFrom) * sizeof(u16),
				(GLsizeiptr)indexCount * sizeof(u16), indices);
	}
	GL.BindBuffer(GL_COPY_WRITE_BUFFER, 0);
}

void NearArena::free(const IVideoDriver::SNearRange &range)
{
	m_vertex_spans.give(range.vertex, range.vertices);
	m_index_spans.give(range.index, range.indices);
}

IVideoDriver::SNearHeld NearArena::held() const
{
	IVideoDriver::SNearHeld h;
	h.bytes = (size_t)m_vertex_spans.capacity() * sizeof(S3DVertexNear) + (size_t)m_index_spans.capacity() * sizeof(u16);
	h.used = (size_t)m_vertex_spans.used() * sizeof(S3DVertexNear) + (size_t)m_index_spans.used() * sizeof(u16);
	return h;
}

u32 NearArena::take(NearSpans &spans, GLuint &buffer, size_t &committed, u32 count, u32 stride)
{
	while (true) {
		if (std::optional<u32> at = spans.take(count))
			return *at;
		if (m_storage == Storage::Sparse) {
			commit(spans, buffer, committed, stride);
			continue;
		}
		const u32 old = spans.capacity();
		if (old >= (1u << 30))
			throw std::runtime_error("near arena: full (over a billion elements)");
		const u32 bigger = old * 2;
		// a new buffer twice as long, the old one's contents copied over on the card
		const GLuint grown = made((size_t)bigger * stride);
		GL.BindBuffer(GL_COPY_READ_BUFFER, buffer);
		GL.BindBuffer(GL_COPY_WRITE_BUFFER, grown);
		GL.CopyBufferSubData(GL_COPY_READ_BUFFER, GL_COPY_WRITE_BUFFER, 0, 0, (GLsizeiptr)old * stride);
		GL.BindBuffer(GL_COPY_READ_BUFFER, 0);
		GL.BindBuffer(GL_COPY_WRITE_BUFFER, 0);
		GL.DeleteBuffers(1, &buffer);
		buffer = grown;
		spans.grow(bigger);
	}
}

void NearArena::commit(NearSpans &spans, GLuint buffer, size_t &committed, u32 stride)
{
	const size_t reserved = (size_t)(stride == sizeof(u16) ? RESERVED_INDICES : RESERVED_VERTICES) * stride;
	const size_t step = (COMMIT_STEP + m_page - 1) / m_page * m_page;
	const size_t whole = reserved / m_page * m_page;
	if (committed >= whole)
		throw std::runtime_error("near arena: its reserved range is full");
	const size_t bytes = std::min(step, whole - committed);
	GL.BindBuffer(GL_COPY_WRITE_BUFFER, buffer);
	GL.BufferPageCommitment(GL_COPY_WRITE_BUFFER, (GLintptr)committed, (GLsizeiptr)bytes, GL_TRUE);
	GL.BindBuffer(GL_COPY_WRITE_BUFFER, 0);
	committed += bytes;
	spans.grow((u32)(committed / stride));
}

namespace
{
GLuint reserved(size_t bytes)
{
	GLuint name = 0;
	GL.GenBuffers(1, &name);
	if (!name)
		throw std::runtime_error("near arena: no buffer made");
	GL.BindBuffer(GL_COPY_WRITE_BUFFER, name);
	GL.BufferStorage(GL_COPY_WRITE_BUFFER, bytes, nullptr, GL.SPARSE_STORAGE_BIT | GL.DYNAMIC_STORAGE_BIT);
	GL.BindBuffer(GL_COPY_WRITE_BUFFER, 0);
	return name;
}

GLuint made(size_t bytes)
{
	GLuint name = 0;
	GL.GenBuffers(1, &name);
	if (!name)
		throw std::runtime_error("near arena: no buffer made");
	GL.BindBuffer(GL_COPY_WRITE_BUFFER, name);
	GL.BufferData(GL_COPY_WRITE_BUFFER, bytes, nullptr, GL_STATIC_DRAW);
	GL.BindBuffer(GL_COPY_WRITE_BUFFER, 0);
	return name;
}
} // namespace

} // namespace video
