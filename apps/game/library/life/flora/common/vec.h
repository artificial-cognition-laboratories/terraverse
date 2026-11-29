// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/world/terragen/src/base/fixed.h"

namespace flora {

// A point or a way in a plant's own voxels, fixed point (its arithmetic: common/maths.h).
struct V
{
	terragen::fix x, y, z;
};

} // namespace flora
