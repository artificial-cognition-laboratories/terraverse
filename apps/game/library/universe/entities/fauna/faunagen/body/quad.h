// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <array>
#include <cstdint>

namespace fauna {

// A face to draw: what a body (beams, body.h) or a model (voxels, voxel/model.h) gives for a pose.
struct Quad
{
	std::array<v3f, 4> corners; // wound so (c1 − c0) × (c2 − c0) points out, as shell::Quads draws them
	v3f normal;                 // outward
	std::array<uint32_t, 4> colour; // 0xRRGGBB, each corner's
};

} // namespace fauna
