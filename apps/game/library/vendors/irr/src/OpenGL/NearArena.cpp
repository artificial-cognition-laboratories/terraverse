// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "NearArena.h"

#include <mt_opengl.h>
#include <stdexcept>

namespace video
{

namespace
{
// ~2 M vertices (56 MB) and ~4 M indices (8 MB) to begin: a few hundred blocks' meshes
constexpr u32 FIRST_VERTICES = 1u << 21, FIRST_INDICES = 1u << 22;
GLuint made(size_t bytes);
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

NearArena::NearArena() :
		m_vertices(made((size_t)FIRST_VERTICES * sizeof(S3DVertexNear))),
		m_indices(made((size_t)FIRST_INDICES * sizeof(u16))),
		m_vertex_spans(FIRST_VERTICES), m_index_spans(FIRST_INDICES)
{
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
	r.vertex = take(m_vertex_spans, m_vertices, vertexCount, sizeof(S3DVertexNear));
	r.index = take(m_index_spans, m_indices, indexCount, sizeof(u16));
	GL.BindBuffer(GL_COPY_WRITE_BUFFER, m_vertices);
	GL.BufferSubData(GL_COPY_WRITE_BUFFER, (GLintptr)r.vertex * sizeof(S3DVertexNear),
			(GLsizeiptr)vertexCount * sizeof(S3DVertexNear), vertices);
	GL.BindBuffer(GL_COPY_WRITE_BUFFER, m_indices);
	GL.BufferSubData(GL_COPY_WRITE_BUFFER, (GLintptr)r.index * sizeof(u16), (GLsizeiptr)indexCount * sizeof(u16), indices);
	GL.BindBuffer(GL_COPY_WRITE_BUFFER, 0);
	return r;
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

u32 NearArena::take(NearSpans &spans, GLuint &buffer, u32 count, u32 stride)
{
	while (true) {
		if (std::optional<u32> at = spans.take(count))
			return *at;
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

namespace
{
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
