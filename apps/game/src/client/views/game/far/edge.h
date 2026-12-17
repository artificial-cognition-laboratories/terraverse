// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"

namespace scene { class ICameraSceneNode; }

namespace far {

class Coverage;

// Where the near world ends and the far land begins, as the far view's depth needs it.
namespace edge {

// How far from the eye (blocks) the nearest map block column the near world doesn't draw is, up to `most`.
float openFrom(const Coverage &coverage, v3f eye, float most);
// The share of the way to the nearest far land the near plane may sit at.
float nearShare(const scene::ICameraSceneNode *camera);

} // namespace edge

} // namespace far
