// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/universe/form/voxels/voxels.h"

/*
	grip: where a hand-sized thing is held, read from its voxels, so no item says it. Its long
	axis is the haft; the fist closes near the light end, and the heavy side (an axe's blade, a
	pick's head) is its edge. In the mesh's frame (held::mesh: a metre a unit, centred).
*/
namespace grip {

struct Grip {
	v3f at;     // where the fist closes
	v3f along;  // unit: from the fist up the haft, toward the head
	v3f edge;   // unit, square to `along` in the picture's plane: toward the heavy side
};

// Throws voxels::Error for a grid with nothing in it.
Grip of(const voxels::Voxels &v);

} // namespace grip
