// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/graph/graph.h"
#include "library/universe/worlds/gen/flora/floragen/src/site/site.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/beams.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/crown.h"
#include "library/universe/worlds/gen/flora/floragen/src/grow/ground.h"

namespace flora {

struct Voxel
{
	int16_t x, y, z; // from its foot, in its grain (y up; the wind blows toward +x)
	Part part;
	uint8_t size;    // a Branch's thickness in sixteenths of its voxel; else 16
};

// A plant as voxels: what's placed in the map and drawn as sprigs, today.
struct Plant
{
	int32_t grain = 1;         // voxels to a block's side
	std::vector<Voxel> voxels; // sorted by y, z, x
	int32_t count[(int)Part::Count] = {};
	int32_t reach = 0, top = 0; // the furthest it gets from its foot sideways, and up (voxels)
	// each voxel's woody neighbours (Wood or Branch), a bit for each of the 26
	// round it: (dy + 1) · 9 + (dz + 1) · 3 + (dx + 1). What joins a thin
	// branch to what it grows from, found once, not each time it's placed
	std::vector<uint32_t> woody;
};

// The furthest any plant reaches from its foot sideways, in blocks: the
// generator grows a chunk's neighbours' trees out to here, and a small
// plant (under a tree's height) is drawn this far past the node it's kept
// in (TestFlora checks both).
constexpr int32_t MOST_REACH = 32, MOST_GROUND_REACH = 6;

// A graph laid as voxels: its stems as rounds of wood (or a thin branch's one voxel), its leaves, its flowers.
Plant voxels(const Graph &graph);

// A plant as it grew, and its voxels (woody neighbours found). A cover has no graph: only its patch.
struct Grown
{
	Graph graph;
	Plant voxels;
	std::vector<Beam> wood; // its beams thick enough to be the world's: what the map holds (the rest is drawn)
	std::vector<CrownCell> leaves; // its leaves as the map holds them (derive/crown.h, 2026-12-24)
	int32_t reach = 0, top = 0; // how far that wood and those leaves get from its foot, sideways and up, in blocks (rounded out)
};
// What of a plant to grow: all of it, or only what the map holds (its graph, wood and leaves: the
// generator's, whose twigs, flowers and fruit are drawn from the graph, never its voxels; sprint 141)
enum class Parts { All, Wood };
// A plant of those traits; `seed` is the individual's (its place's roll).
Grown grown(const Traits &traits, uint32_t seed, Parts parts = Parts::All, const Ground &ground = Ground{});
inline Plant grow(const Traits &traits, uint32_t seed) { return grown(traits, seed).voxels; }

} // namespace flora
