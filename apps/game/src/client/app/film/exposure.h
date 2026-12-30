// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include <dimension2d.h>
#include <vector>

namespace video { class IVideoDriver; class IImage; }

namespace film {

// A picture: RGB, 8 bits each, the top row first.
struct Picture
{
	core::dimension2du size;
	std::vector<u8> rgb;
	const u8 *at(u32 x, u32 y) const { return &rgb[3 * ((size_t)y * size.Width + x)]; }
	u8 *at(u32 x, u32 y) { return &rgb[3 * ((size_t)y * size.Width + x)]; }
};

// What's drawn now, read back from the card (which it waits for).
Picture readBack(video::IVideoDriver *driver);

/*
	One frame's pictures added up as light, as a film's exposed while its shutter's open: moving
	things blur along their way, and with the camera moved a little each time, edges soften and
	what's out of focus spreads. The average is of light, not of the numbers a screen's sent.
*/
class Exposure
{
public:
	void add(Picture picture);
	u32 count() const { return m_count; }
	// The picture, and it's empty again
	Picture develop();

private:
	Picture m_only;           // while there's one, it as it came: nothing's lost to rounding
	std::vector<float> m_sum; // light, once there are more
	u32 m_count = 0;
};

} // namespace film
