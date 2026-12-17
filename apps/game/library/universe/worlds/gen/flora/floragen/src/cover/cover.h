// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/derive/voxels.h"

namespace flora {

/*
	A cover, not a plant: a patch of ground in sixteenths, each column as
	high as the cover stands there: smooth swelling cushions (moss), or
	separate blades of uneven height with the odd seed head over them
	(turf). Thinner toward its edge. It has no graph: it's laid as voxels.
*/
Plant cover(const Traits &traits, uint32_t seed);

} // namespace flora
