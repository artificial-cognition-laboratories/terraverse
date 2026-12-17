// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/graph/graph.h"
#include "library/universe/worlds/gen/flora/floragen/src/grow/ground.h"
#include "library/universe/worlds/gen/flora/floragen/src/site/site.h"

namespace flora {

/*
	The plant generator: every plant from one set of traits. A plant is axes
	bearing organs. Stems rise from its foot; each is a line grown a voxel
	at a time, bending up, over or about as its genes say; at each node
	along it, turned on from the last, it bears branches (axes one level
	down, grown the same way), leaves, or nothing; at its tip, a crowning
	cluster of leaves and a flower.

	A pine, an oak, a bamboo, a banana, a monstera, a fern, a tussock and a
	cactus are this one routine with different numbers. `seed` is the
	individual's (its place's roll). A cover isn't grown here (cover/). It grows
	to `ground` (grow/ground.h): flat, as everywhere until the generator hands
	its land in.
*/
Graph graph(const Traits &traits, uint32_t seed, const Ground &ground = Ground{});

} // namespace flora
