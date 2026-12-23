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
class Tiling;

// A far tile as it's drawn this frame: where, and how near its nearest point may be (scene units)
struct Placed
{
	const Drawn *tile;
	core::matrix4 world;
	float near;
	float far = 0; // its farthest from the eye (scene units)
	// its faces wound the other way on screen: its region's grid lies on the planet mirrored (or its placing does), so
	// what faces away from the eye is its front's culling, not its back's (2026-12-23: crowns drawn backface-culled)
	bool mirrored = false;
	// what it draws, in its own space (its land's and plants' boxes joined): what the GPU's cull tests (batch/cull.h)
	aabb3f local{ v3f(0) };
};

struct Sight
{
	const std::vector<Drawn> &tiles;
	const AtlasView &view;
	const scene::ICameraSceneNode &camera;
	const Tiling &tiling; // its regions' grids on the planet: which lie mirrored
};
// Each tile placed on the planet as `view` draws it this frame, those out of the camera's sight left out, nearest
// first (the depth test then turns away what's behind before it's shaded). Found once a frame for the far view's passes
// (each found them again: three times over every tile, most of its time drawing).
std::vector<Placed> inSight(const Sight &sight);

} // namespace far
