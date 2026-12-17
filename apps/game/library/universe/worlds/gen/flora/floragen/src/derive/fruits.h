// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/derive/bones.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/mesh.h"
#include <array>
#include <functional>
#include <vector>

/*
	A plant's fruit drawn (sprint 173): its bunch laid as voxels once (fruit/fruit.h), `grain` to a block as its leaves
	are, and placed where it bears (Graph::fruits) on the grid's own cells, turned a quarter at a time toward the way
	it hangs out, each riding the bone of where it hangs.
*/
namespace flora::mesh::fruits {

struct Opts
{
	int32_t grain;        // cells to a block
	bool flecked = false; // each cell flecked (shell::Laid::flecked)
	std::vector<bool> picked; // by Graph::fruits, those not there (sprint 178); past its end, all are
};

// Its quads, each fruit's face's blush in Quad::young (paint::corner deepens it)
std::vector<Quad> quads(const Graph &graph, const bones::Finder &find, const Opts &opts);

// Its quads at the finest of `grains` they're under `most` at (the coarsest, if none), each cell flecked at
// `flecks_from` cells to a block or finer: the grain they're laid at too
struct Fitted
{
	std::vector<Quad> quads;
	int32_t grain;
};
Fitted fitted(const Graph &graph, const bones::Finder &find, const std::vector<int32_t> &grains, size_t most, int32_t flecks_from,
		const std::vector<bool> &picked = {});

// Round each of its fruit (by Graph::fruits), as it hangs at `grain` to a block: blocks from its foot node's middle (x, z)
// and its floor (y), unbent. What a player aims at to pick one (sprint 178).
struct Box
{
	std::array<float, 3> least, most;
};
std::vector<Box> boxes(const Graph &graph, const bones::Finder &find, int32_t grain);

// Its cells, each with the bone it rides, as `into` lays them in a grid of opts.grain to a block
using Into = std::function<void(std::array<int32_t, 3> cell, Part part, int32_t bone)>;
void lay(const Graph &graph, const bones::Finder &find, const Opts &opts, const Into &into);

} // namespace flora::mesh::fruits
