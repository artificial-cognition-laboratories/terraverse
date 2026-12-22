// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/map/march/census.h"
#include <mt_opengl.h>
#include <array>
#include <stdexcept>

namespace march {

namespace {
using GLuint = unsigned int; // as mt_opengl.h types them (privately)
constexpr GLuint BINDING = 0; // ground_march's census buffer's (MARCH_CENSUS)
} // namespace

Census::Census()
{
	if (!GL.BindBufferBase || !GL.GetBufferSubData || !GL.MemoryBarrier)
		throw std::runtime_error("ground_march_census needs shader storage buffers (OpenGL 4.3), which this driver hasn't");
	GL.GenBuffers(1, &m_buffer);
	GL.BindBuffer(GL.SHADER_STORAGE_BUFFER, m_buffer);
	GL.BufferData(GL.SHADER_STORAGE_BUFFER, SLOTS * sizeof(GLuint), nullptr, GL.DYNAMIC_READ);
	GL.BindBuffer(GL.SHADER_STORAGE_BUFFER, 0);
}

Census::~Census()
{
	GL.DeleteBuffers(1, &m_buffer);
}

void Census::begin()
{
	const std::array<GLuint, SLOTS> zero{};
	GL.BindBuffer(GL.SHADER_STORAGE_BUFFER, m_buffer);
	GL.BufferSubData(GL.SHADER_STORAGE_BUFFER, 0, sizeof(zero), zero.data());
	GL.BindBuffer(GL.SHADER_STORAGE_BUFFER, 0);
	GL.BindBufferBase(GL.SHADER_STORAGE_BUFFER, BINDING, m_buffer);
}

Census::Counts Census::read()
{
	// the shader's writes made visible to a read of the buffer, then read (the driver waits for the draws)
	GL.MemoryBarrier(GL.BUFFER_UPDATE_BARRIER_BIT);
	std::array<GLuint, SLOTS> got{};
	GL.BindBuffer(GL.SHADER_STORAGE_BUFFER, m_buffer);
	GL.GetBufferSubData(GL.SHADER_STORAGE_BUFFER, 0, sizeof(got), got.data());
	GL.BindBuffer(GL.SHADER_STORAGE_BUFFER, 0);
	GL.BindBufferBase(GL.SHADER_STORAGE_BUFFER, BINDING, 0);
	return Counts{ .fragments = got[0], .outside = got[1], .hit = got[2], .missed = got[3], .steps = got[4], .skips = got[5] };
}

} // namespace march
