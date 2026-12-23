// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "Common.h"

namespace video
{

/*
	Terraverse (2026-12-23): what one pass draws marked in the stencil buffer, so a pass after draws only where it
	didn't (IVideoDriver::stencilMark): the near world's solids marked, the far view drawn only round them, never
	shaded under them to be drawn over. And the depth put back to its far end where nothing's marked
	(depthResetUnmarked), so what's drawn in its own depth there (the far view's) leaves none behind. The driver's
	(COpenGL3DriverBase owns one): its GL state through the driver's cache, on the main thread.
*/
class Stencil
{
public:
	explicit Stencil(COpenGL3CacheHandler &cache);
	~Stencil();
	Stencil(const Stencil &) = delete;
	Stencil &operator=(const Stencil &) = delete;

	// the bound framebuffer's stencil bits (0: none, and marking does nothing)
	static u32 bits();
	void mark(bool on);
	void onlyUnmarked(bool on);
	void depthResetUnmarked();

private:
	COpenGL3CacheHandler &m_cache;
	GLuint m_program = 0, m_vao = 0; // depthResetUnmarked's: a triangle over the screen, no attributes
};

} // namespace video
