// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <IVideoDriver.h>
#include <matrix4.h>
#include <array>
#include "library/platform/base/irrlichttypes_bloated.h"

namespace far {

/*
	The far view's tiles hidden last frame, left undrawn this one, on the GPU (2026-12-23). Two depths are folded into
	pyramids, each texel the farthest of what it covers (keep): the far land's, after its pass (Depth::Land), and the
	near world's solids, drawn over the far view wherever they are (Depth::Near). Next frame, before the land's drawn,
	each command's tile box is placed as last frame's camera saw it and tested: wholly behind the land that was there,
	or wholly where the near world covered the screen, its command's instances are set to 0 (hide). What last frame
	didn't see (off its screen, or behind its near plane) is drawn. A tile coming out from behind a hill is drawn a
	frame late; a camera that jumped (its offset stepping, a teleport) hides nothing that frame.

	The depth is read from the framebuffer bound as the land's drawn, when it's a texture (the pipeline's 3D target),
	multisampled or not (fsaa: its pyramid's first level the farthest of every sample); the default framebuffer keeps
	nothing and hides nothing. Main thread only: its GL state is
	the driver's (its programs through runCompute; its textures on a unit no material uses, put back as they were).
*/
class Cull
{
public:
	struct Opts
	{
		video::IVideoDriver *driver;
	};
	explicit Cull(Opts o);
	~Cull();
	Cull(const Cull &) = delete;
	Cull &operator=(const Cull &) = delete;

	struct Hide
	{
		u32 instances = 0, boxes = 0, commands = 0; // the batch's frame (Batch::Frame)
		u32 first = 0, count = 0;                    // the commands to test (not the under pass's: its own depth)
		v3f eye;                                      // the camera, where it's drawn from this frame
	};
	// The commands' tiles hidden last frame set to none, if there's a last frame to go by
	void hide(const Hide &h);
	enum class Depth
	{
		Land, // the far land's: a tile behind it is hidden
		Near, // the near world's solids: a tile wholly under them is hidden, whatever their depth
	};
	// A depth just drawn, kept for the next frame: drawn from `view_projection`, the eye at `eye`
	void keep(Depth which, const core::matrix4 &view_projection, v3f eye);

	// Tests of a recent frame (one in SAMPLE, read back a few frames late): commands tested, hidden
	u32 tested() const { return m_tested; }
	u32 hidden() const { return m_hidden; }

private:
	// a depth kept
	struct Pyramid
	{
		u32 texture = 0;                       // R32F, the farthest depth of each texel's patch, level by level
		u32 width = 0, height = 0, levels = 0; // its first level's
		u32 depth_width = 0, depth_height = 0; // the depth it's from
		bool kept = false;
		core::matrix4 view_projection;
		v3f eye;
	};
	void size(Pyramid &p, u32 width, u32 height);

	video::IVideoDriver *m_driver;
	u32 m_pyramid_program = 0, m_pyramid_ms_program = 0, m_cull_program = 0;
	std::array<Pyramid, 2> m_pyramids; // by Depth
	// tested, hidden: atomics, counted a frame in SAMPLE and read back a few frames on (each frame, the readback's
	// copy and fence left the GPU idle: ~3 ms of the far view's GPU time)
	static constexpr u32 SAMPLE = 16;
	std::array<u32, 2> m_counts{};
	u32 m_frame = 0;
	u32 m_tested = 0, m_hidden = 0;
};

} // namespace far
