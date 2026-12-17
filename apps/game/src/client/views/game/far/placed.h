// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <matrix4.h>
#include <vector>

class AtlasView;
namespace scene { class ICameraSceneNode; }

namespace far {

struct Drawn;

// A far tile as it's drawn this frame: where, and how near its nearest point may be (scene units)
struct Placed
{
	const Drawn *tile;
	core::matrix4 world;
	float near;
};

// Each tile placed on the planet as `view` draws it this frame, those out of the camera's sight left out. Found once
// a frame for the far view's passes (each found them again: three times over every tile, most of its time drawing).
std::vector<Placed> inSight(const std::vector<Drawn> &tiles, const AtlasView &view, const scene::ICameraSceneNode &camera);

} // namespace far
