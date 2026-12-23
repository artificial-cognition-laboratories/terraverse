// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/batch/shapes.h"
#include <mt_opengl.h>
#include "library/platform/trace/trace.h"
#include "src/engine/platform/system/log.h"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <stdexcept>

namespace far {

namespace {
// as mt_opengl.h types them (privately)
using GLuint = unsigned int;
using GLint = int;
using GLenum = unsigned int;
using GLintptr = std::intptr_t;
using GLsizeiptr = std::ptrdiff_t;
} // namespace

Shapes::Shapes()
{
	if (!GL.BindBufferBase || !GL.CopyBufferSubData || !GL.TexBuffer)
		throw std::runtime_error("far view: its tiles' shapes need shader storage buffers (OpenGL 4.3), which this driver hasn't");
	GL.GenTextures(1, &m_texture);
	// sparse, if the driver has it (no page size: it hasn't)
	GLint page = 0;
	if (GL.BufferStorage && GL.BufferPageCommitment) {
		GL.GetIntegerv(GL.SPARSE_BUFFER_PAGE_SIZE, &page);
		while (GL.GetError() != 0) {
		}
	}
	GLint most = 0; // texels a buffer texture may span
	GL.GetIntegerv(0x8C2B, &most); // GL_MAX_TEXTURE_BUFFER_SIZE
	if (page > 0 && (u32)most >= RESERVED) {
		m_page = (size_t)page;
		GL.GenBuffers(1, &m_buffer);
		GL.BindBuffer(GL.COPY_WRITE_BUFFER, m_buffer);
		GL.BufferStorage(GL.COPY_WRITE_BUFFER, (GLsizeiptr)RESERVED * TEXEL, nullptr, GL.SPARSE_STORAGE_BIT | GL.DYNAMIC_STORAGE_BIT);
		GL.BindBuffer(GL.COPY_WRITE_BUFFER, 0);
		bind();
		commit(FIRST);
	} else {
		grow(FIRST);
	}
}

Shapes::~Shapes()
{
	GL.DeleteTextures(1, &m_texture);
	GL.DeleteBuffers(1, &m_buffer);
}

Shapes::Range Shapes::put(const float *texels, u32 count)
{
	const Range r{ m_spans.take(count), count };
	if (m_spans.end() > m_capacity && m_page) {
		if (m_spans.end() > RESERVED)
			throw std::runtime_error("far view: its tiles' shapes are past their reserved gigabyte");
		commit(m_spans.end());
	} else if (m_spans.end() > m_capacity) {
		u32 capacity = m_capacity;
		while (capacity < m_spans.end())
			capacity *= 2;
		grow(capacity);
	}
	GL.BindBuffer(GL.COPY_WRITE_BUFFER, m_buffer);
	GL.BufferSubData(GL.COPY_WRITE_BUFFER, (GLintptr)r.first * TEXEL, (GLsizeiptr)count * TEXEL, texels);
	GL.BindBuffer(GL.COPY_WRITE_BUFFER, 0);
	return r;
}

void Shapes::give(const Range &range)
{
	if (!range.count)
		return;
	m_spans.give(range.first, range.count);
	// sparse: what's past the last tile's shape given back to the card, a step's headroom kept
	if (!m_page)
		return;
	const size_t step = (STEP + m_page - 1) / m_page * m_page, end = (size_t)m_spans.trim() * TEXEL;
	size_t backed = (size_t)m_capacity * TEXEL;
	if (backed < end + 2 * step || backed <= (size_t)FIRST * TEXEL)
		return;
	TF_ZONE("Far view: shapes given back");
	const size_t keep = std::max((end + step - 1) / step * step + step, (size_t)FIRST * TEXEL / step * step);
	GL.BindBuffer(GL.COPY_WRITE_BUFFER, m_buffer);
	GL.BufferPageCommitment(GL.COPY_WRITE_BUFFER, (GLintptr)keep, (GLsizeiptr)(backed - keep), false);
	GL.BindBuffer(GL.COPY_WRITE_BUFFER, 0);
	m_capacity = (u32)(keep / TEXEL);
}

void Shapes::grow(u32 capacity)
{
	TF_ZONE("Far view: shapes grown");
	const auto from = std::chrono::steady_clock::now();
	GLuint grown = 0;
	GL.GenBuffers(1, &grown);
	if (!grown)
		throw std::runtime_error("far view: no buffer made for its tiles' shapes");
	GL.BindBuffer(GL.COPY_WRITE_BUFFER, grown);
	GL.BufferData(GL.COPY_WRITE_BUFFER, (GLsizeiptr)capacity * TEXEL, nullptr, GL.DYNAMIC_DRAW);
	if (m_buffer) {
		// (what's there copied on the card: tiles' ranges keep their places)
		GL.BindBuffer(GL.COPY_READ_BUFFER, m_buffer);
		GL.CopyBufferSubData(GL.COPY_READ_BUFFER, GL.COPY_WRITE_BUFFER, 0, 0, (GLsizeiptr)m_capacity * TEXEL);
		GL.BindBuffer(GL.COPY_READ_BUFFER, 0);
		GL.DeleteBuffers(1, &m_buffer);
	}
	GL.BindBuffer(GL.COPY_WRITE_BUFFER, 0);
	m_buffer = grown;
	m_capacity = capacity;
	bind();
	infostream << "far view: its shapes' buffer grown to " << ((size_t)capacity * TEXEL >> 20) << " MB in "
			   << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count() << " ms"
			   << std::endl;
}

void Shapes::commit(u32 capacity)
{
	TF_ZONE("Far view: shapes backed");
	const size_t step = (STEP + m_page - 1) / m_page * m_page;
	size_t backed = (size_t)m_capacity * TEXEL;
	GL.BindBuffer(GL.COPY_WRITE_BUFFER, m_buffer);
	while (backed < (size_t)capacity * TEXEL) {
		const size_t bytes = std::min(step, (size_t)RESERVED * TEXEL - backed);
		GL.BufferPageCommitment(GL.COPY_WRITE_BUFFER, (GLintptr)backed, (GLsizeiptr)bytes, true);
		backed += bytes;
	}
	GL.BindBuffer(GL.COPY_WRITE_BUFFER, 0);
	m_capacity = (u32)(backed / TEXEL);
}

void Shapes::bind()
{
	// (the texture made over the buffer, on its own unit: no binding Irrlicht keeps is changed)
	GLint active = 0;
	GL.GetIntegerv(GL.ACTIVE_TEXTURE, &active);
	GL.ActiveTexture(GL.TEXTURE0 + UNIT);
	GL.BindTexture(GL.TEXTURE_BUFFER, m_texture);
	GL.TexBuffer(GL.TEXTURE_BUFFER, GL.RGBA32F, m_buffer);
	GL.BindTexture(GL.TEXTURE_BUFFER, 0);
	GL.ActiveTexture((GLenum)active);
}

} // namespace far
