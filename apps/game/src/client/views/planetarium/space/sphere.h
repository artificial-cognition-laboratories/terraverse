// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "irr_ptr.h"
#include "library/platform/base/irrlichttypes_bloated.h"
#include <CMeshBuffer.h>

namespace planetarium {

// A unit sphere, its normals its points, white: a body's shape (SystemLayer) and the sky's (Galaxy::Frame)
irr_ptr<scene::SMeshBuffer> unitSphere();

} // namespace planetarium
