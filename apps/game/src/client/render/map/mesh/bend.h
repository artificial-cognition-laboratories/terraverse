// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"

struct MeshCollector;
namespace planet { class Atlas; }

// An atlas's mesh, its vertices (BS, from the block's lowest node) put on the planet by its
// grid's chart, round the block's middle (planet::Atlas::blockChart), its normals turned with it,
// each of a cut cell's triangles first clipped to its grid's territory. A block of no cells has
// no faces.
void bendOntoAtlas(MeshCollector &collector, const planet::Atlas &atlas, v3s16 blockpos);
