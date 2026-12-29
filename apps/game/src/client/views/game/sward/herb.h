// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/platform/base/irrlichttypes.h"
#include "src/engine/runtime/state/map/block/mapnode.h"

namespace sward {

/*
	A small plant drawn from its sprite (2026-12-23): a plant block in its cell of the quarter grid, or a plot's crop at
	its stage. The block mesher hands these over rather than drawing them (MapBlockMesh::herbs), and they're drawn as
	the grass is, instances chosen on the GPU each frame by distance (sward::Gpu, sward::Sprites): crossed near, one
	quad facing the eye further off, thinning to the reach. Its sprite's mesh (Sprites: two quads crossed at `turn` ± 45°,
	or three leaning out from its foot) is `half` blocks either side of its middle and `tall` blocks high. Plain values: made on a mesh thread.
*/
struct Herb
{
	v3s16 stand;          // the node it stands in (absolute)
	float x = 0.5f, z = 0.5f; // its middle in that node, from its corner (0..1)
	float lift = 0;       // its foot over the node's floor, blocks
	float half = 0.70710678f, tall = 1; // blocks
	float turn = 0;       // degrees about up, its crossing's from ±45°
	float tilt = 0;       // how far its top may lean off its foot, of its height (which way, Lay rolls)
	content_t content = CONTENT_IGNORE; // the node whose sprite it is
};

} // namespace sward
