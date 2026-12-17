// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/fauna/faunagen/src/body/quad.h"
#include "library/universe/entities/fauna/faunagen/src/rig/pose.h"
#include "library/universe/entities/fauna/faunagen/src/rig/rig.h"
#include <array>
#include <cstdint>
#include <vector>

/*
	A posed body as its bones: each a square beam from end to end (the lab's
	look at the skeleton under a model, voxel/),
	tapering from one girth to the other, as flora draws wood. Coloured by
	its region from the coat, and countershaded as most animals are: the
	back's colour on top, the belly's beneath, blended down each side.
*/
namespace fauna {

std::vector<Quad> body(const Rig &rig, const Pose &pose, const Coat &coat);

} // namespace fauna
