// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/graph/graph.h"
#include <array>
#include <cstddef>
#include <vector>

/*
	A plant's look, voxel styled: its graph drawn as quads, in blocks from
	its foot (y up). Floats: this is what's seen, never what decides.

	- Wood (and a green stem) is its beams (derive/beams.h);
	- a leaf is its Form laid as voxels once (a template for each of a few
	  tilts) and placed on the graph turned to its way and scaled to its
	  size, so a crown of a thousand leaves is meshed a handful of times;
	- a flower is its stalk and a cube of bloom.

	Positions are as the map's: x and z from the middle of the foot node, y
	from its floor, a voxel's middle half a voxel up.

	The leaves' voxels are as fine as `budget` allows (sixteenths of a
	block down to whole blocks): the knob a coarser level turns. As Voxels,
	the plant is the world's voxels at the grain asked for, as the ground is
	at that distance: no budget, each coarser grain the same plant.
*/
namespace flora::mesh {

struct Quad
{
	std::array<std::array<float, 3>, 4> corner; // counter-clockwise seen from outside
	std::array<float, 3> normal;
	std::array<float, 4> shade{ 1, 1, 1, 1 }; // each corner's sky past the plant itself (derive/shade.h), 0..1
	Part part;
	// how it's painted (derive/paint.h): its cell's fleck (0 darker, 1 as it is, 2 lighter; bark's in streaks up the
	// stem), and how young and how thin the beam it rides is, 0..255
	uint8_t fleck = 1, young = 0, thin = 0;
	int32_t bone = -1; // the bone it rides (derive/bones.h), −1 none
};

// Which of its wood is drawn: all of it, only what the map doesn't hold (derive/beams: solid()), or none.
enum class Wood : uint8_t { All, Thin, None };
// Its leaves: each its own shape; all laid in one grid, the faces between them hidden; or the whole plant (stems,
// leaves, flowers) laid in one grid as the world's voxels, `leaf_grain` to a block, the same size whatever the plant.
enum class Leaves : uint8_t { Shaped, Merged, Voxels };

struct Opts
{
	size_t budget = 150000; // quads, leaves and all, it aims under
	int32_t leaf_grain = 0; // the leaves' voxels to a block; 0: the finest the budget allows
	Wood wood = Wood::All;
	Leaves leaves = Leaves::Shaped;
	// Leaf voxels left out, 0..1 (sprint 178): a crown seen through, its gaps where each cell's hash falls, the same
	// every time; its other leaves' faces round a gap drawn, so it's open, not hollow. Leaves::Voxels only
	float gaps = 0;
	std::vector<bool> picked; // its fruit picked, by Graph::fruits (sprint 178): left out. Shorter: the rest aren't
	// Its leaves laid (Leaves::Voxels only): a standing tree's are the map's (derive/crown.h, 2026-12-24), and its crown
	// drawn is its twigs, flowers and fruit
	bool leaved = true;
};

struct Mesh
{
	std::vector<Quad> quads;
	int32_t leaf_grain = 0;
	size_t beams = 0, templates = 0;
};

Mesh build(const Graph &graph, const Opts &opts);

// A cell of a plant laid as the world's voxels: where (x and z from its foot node's middle, y from its floor, in
// cells of 1/grain blocks) and what of it.
struct Voxel
{
	std::array<int32_t, 3> at;
	Part part;
};
// The plant as Leaves::Voxels lays it, `grain` to a block, as cells (what the far view stamps; build draws them).
std::vector<Voxel> voxels(const Graph &graph, int32_t grain, Wood wood);

} // namespace flora::mesh
