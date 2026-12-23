// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include <array>

namespace video { class IVideoDriver; }

namespace far {

/*
	How many pixels the far land shades (2026-12-23, far_view_count_pixels): each its shader runs for counted on the GPU
	(an atomic a pixel, so dear: a frame in SAMPLE, and only when asked), by pass, beside the screen's own count. What
	the land costs is what it shades: this says how much of that the near world then draws over. The counts read a
	frame or two late (two buffers), into the debugger's counters.
*/
class Pixels
{
public:
	struct Opts
	{
		video::IVideoDriver *driver;
	};
	explicit Pixels(Opts o);
	~Pixels();
	Pixels(const Pixels &) = delete;
	Pixels &operator=(const Pixels &) = delete;

	static constexpr u32 BINDING = 4; // the shader's FarPixels
	// A frame begins: whether its pixels are counted (its buffer zeroed and bound if so)
	bool begin(u32 screen_pixels);
	// ... and its far land drawn: the count read back later
	void end();

private:
	video::IVideoDriver *m_driver;
	std::array<u32, 2> m_buffers;
	u32 m_frame = 0;
	bool m_counting = false;
	u32 m_screen = 1;
};

} // namespace far
