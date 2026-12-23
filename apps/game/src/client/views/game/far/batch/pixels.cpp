// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/batch/pixels.h"
#include "library/platform/trace/trace.h"
#include <IVideoDriver.h>
#include <mt_opengl.h>

namespace far {

namespace {
constexpr u32 SAMPLE = 16;                   // a frame in this many counted
constexpr u32 ALL_BARRIER_BITS = 0xFFFFFFFFu; // GL_ALL_BARRIER_BITS
} // namespace

Pixels::Pixels(Opts o) :
	m_driver(o.driver),
	m_buffers({})
{
	for (u32 &b : m_buffers)
		b = m_driver->addGpuBuffer(2 * sizeof(u32), video::IVideoDriver::E_GPU_BUFFER_START::Zeroed);
}

Pixels::~Pixels()
{
	for (const u32 b : m_buffers)
		m_driver->removeGpuBuffer(b);
}

bool Pixels::begin(u32 screen_pixels)
{
	m_frame++;
	m_counting = m_frame % SAMPLE == 0;
	if (!m_counting)
		return false;
	const u32 buffer = m_buffers[(m_frame / SAMPLE) % m_buffers.size()];
	// (what this buffer counted two samples ago, read now: done by then)
	u32 counts[2];
	if (m_driver->readGpuBuffer(buffer, counts, sizeof(counts))) {
		trace::count("Far view: land pixels shaded [% of screen]", 100.0 * counts[0] / m_screen, trace::Fold::Last);
		trace::count("Far view: under pixels shaded [% of screen]", 100.0 * counts[1] / m_screen, trace::Fold::Last);
	}
	m_screen = std::max(screen_pixels, 1u);
	const u32 zero[2] = { 0, 0 };
	m_driver->writeGpuBuffer(buffer, 0, zero, sizeof(zero));
	GL.BindBufferBase(GL.SHADER_STORAGE_BUFFER, BINDING, buffer);
	return true;
}

void Pixels::end()
{
	if (!m_counting)
		return;
	GL.MemoryBarrier(ALL_BARRIER_BITS); // (the shader's writes seen by the read back)
	m_driver->beginReadGpuBuffer(m_buffers[(m_frame / SAMPLE) % m_buffers.size()]);
	m_counting = false;
}

} // namespace far
