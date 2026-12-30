// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/render/camera/camera.h"
#include "library/platform/base/irrlichttypes.h"

namespace film::lens {

struct Glass
{
	float aperture = 0; // f-number; 0: all's sharp
	float focus = 1;    // nodes to what's sharp
	u32 across = 1;     // the picture's width, px
};

// One of the views a frame's the mean of, the `sub`th from 0: over its pixels and through the lens's opening, a little
// apart each time, so edges are soft and what's near or past the focus blurs. The same every run
camera::Pose through(const camera::Pose &pose, const Glass &glass, u32 sub);

} // namespace film::lens
