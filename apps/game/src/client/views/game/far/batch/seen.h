// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <IVideoDriver.h>
#include <matrix4.h>
#include "library/platform/base/irrlichttypes_bloated.h"

namespace far {

/*
	Which of the far view's tiles show a pixel this frame, asked of the depth drawn before them (2026-12-23): with the
	far view drawn after the near world's solids, its trees and herbs (far_view_round), each command's box (a tile's
	block of ground, a quarter of its crowns: Batch) is drawn against their depth (IVideoDriver::runProbe), and a
	fragment of it that passes marks it seen; each not seen is set to no instances (hide). Exact to the pixel, so a forest's gaps keep what shows
	through them and nothing else, as last frame's farthest-depth pyramid (batch/cull.h) can't: one gap in a patch and
	the patch was open. A box across the camera's near plane is drawn whatever it showed. Main thread only.
*/
class Seen
{
public:
	struct Opts
	{
		video::IVideoDriver *driver;
	};
	explicit Seen(Opts o);
	~Seen();
	Seen(const Seen &) = delete;
	Seen &operator=(const Seen &) = delete;

	struct Hide
	{
		u32 instances = 0, commands = 0; // the batch's frame (Batch::Frame)
		u32 boxes = 0;                   // each command's (Batch::Frame::command_boxes)
		u32 count = 0;                   // its commands, all tested
		core::matrix4 view_projection;               // the camera's, as the depth there was drawn
	};
	// Each command whose box shows no pixel of the depth drawn so far set to none
	void hide(const Hide &h);

private:
	video::IVideoDriver *m_driver;
	u32 m_probe = 0, m_apply = 0, m_clear = 0; // the boxes drawn; the commands hidden by what they marked; marks cleared
	u32 m_marks = 0;                           // a uint a slot: seen
	size_t m_marks_n = 0;
};

} // namespace far
