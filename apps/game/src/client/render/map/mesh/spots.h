// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/platform/base/irrlichttypes.h"
#include "library/universe/worlds/sim/flora/plot/plot.h"
#include "src/engine/runtime/state/map/block/mapnode.h"
#include <array>
#include <optional>
#include <vector>

namespace crops { class Crops; }

namespace spots {

/*
	The quarter grid's plants as a mesh draws them (sprint 171): each spot's
	plant at its stage, two crossed quads of its sprite, its width and height.
	What grew there by itself, and any grass, stands as it likes: turned any
	way, off its cell's middle, taller or shorter (2026-12-28: square to the
	grid, a field's sprites joined into sheets that vanished seen edge on);
	what's sown keeps its row, a touch uneven. All by where it is, so it's
	the same each time it's made. It's still its cell that's aimed at
	(field/hands). Values only: the mesh generator lights and lays them
	(MapblockMeshGenerator::drawSpots).
*/
struct Sprite
{
	v3s16 ground;      // the node of ground that keeps it (absolute)
	float x, z;        // its middle on that node's top, from its corner (0..1)
	content_t content; // its stage's sprite node
	float tilt = 0;    // how far it may lean, of its height
	// its quads, BS, from its foot (on the ground, x and z at its middle), each corner as plantlike's are: a plant's two
	// crossed, a tilled spot's one flat on the ground
	std::vector<std::array<v3f, 4>> quads;
};

// Every spot's sprite of these plots, now (game minutes)
// (and each tilled spot's soil, drawn with `tilled`'s tile; none: not drawn)
std::vector<Sprite> of(const std::vector<std::pair<v3s16, plot::Plot>> &plots, const crops::Crops &crops, u32 now,
		std::optional<content_t> tilled);
// A stage's height (sixteenths) as it's drawn, blocks: whole quarters, one at least (2026-12-22)
float tallOf(int sixteenths);

} // namespace spots
