// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/fauna/faunagen/src/rig/rig.h"
#include <cstdint>
#include <optional>

/*
	What covers a body (sprint 195), cube by cube: fur standing out past its rounds in tufts (a rig's shag), and
	snow and ice caked on its upper surfaces in blotches (its frost). Both come from the cube's place alone, so the
	same creature is covered the same on every machine.
*/
namespace fauna::cover {

// How far past its rounds a rig's fur reaches at most (m), at a grain: none without shag.
float reach(const Rig &rig, float grain);

// Whether a cube just outside a bone's round is fur: `outside` m out, at cube (i, j, k) of its grid. Only the body's
// coat grows it: never hands, feet, the face, a beak or a horn.
bool tuft(const Rig &rig, Part part, float outside, int i, int j, int k, float grain);

// The colour snow or ice makes a cube with open air `open` cubes over it (0: none, its top), if its frost reaches it.
// `at` is where it stands (m), for its blotch.
std::optional<uint32_t> frost(const Rig &rig, int open, v3f at, float grain);

} // namespace fauna::cover
