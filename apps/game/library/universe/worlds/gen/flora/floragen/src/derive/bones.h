// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/graph/graph.h"
#include <array>
#include <vector>

/*
	A plant's skeleton: a bone for each of its beams (derive/beams.h, in
	their order), hinged where it leaves the bone it grows from. What a
	bone is, is the graph's; how stiff it is, is a beam's physics: a beam
	bends back with k = 3·E·I / L (I = (2h)⁴ / 12, its square section), so
	a grass blade folds, a twig flicks, a shrub's stems give and a trunk
	doesn't move, none of it set by hand. E is wood's or a green stem's.

	Floats, in blocks from its foot's floor (as its mesh): it's how it's
	seen to move, never what decides. Its mesh's quads say which bone each
	rides (mesh::Quad::bone), so leaves move whole with their twig.
*/
namespace flora::bones {

using F3 = std::array<float, 3>;

struct Bone
{
	int32_t parent; // the bone it grows from, or −1: from the ground
	F3 pivot, tip;  // its ends at rest
	float half;     // its half-width
	float stiffness; // N·m a radian it's bent (3·E·I / L)
	float mass;      // kg, it and all that grows from it, leaves and all
	float reach;     // how far that all reaches from its pivot
	F3 leaves;       // the middle of the leaves it bears (none: its own middle)
	float leaf_radius; // and how far they spread round it (0: none)
	bool solid;      // the map's (a tree's thick wood): never bends
};

std::vector<Bone> of(const Graph &graph);

// Which bone (an index into of()) bears the point `point` of axis `axis`: what a leaf or a bud rides.
class Finder
{
public:
	explicit Finder(const Graph &graph);
	int32_t at(int32_t axis, int32_t point) const;
	int32_t tipOf(int32_t axis) const;
	// The bone leaf `leaf` (of graph.leaves) rides: its own, if it's large enough to have one, else its stem's.
	int32_t leaf(size_t leaf) const;
	// Whether it has its own (a blade that's bent where it's touched, at its stalk)
	bool own(size_t leaf) const { return m_own[leaf] >= 0; }

	// A leaf this long (blocks) or longer is a bone of its own; the largest LEAF_BONES of a plant at most
	static constexpr float LEAF_BONE = 0.4f;
	static constexpr size_t LEAF_BONES = 256;

private:
	std::vector<std::vector<std::pair<int32_t, int32_t>>> m_runs; // by axis: each beam's last point, and its index
	std::vector<int32_t> m_stem; // by leaf: the bone of the stem it grows on
	std::vector<int32_t> m_own;  // by leaf: its own bone, or −1 (after every beam's, in leaf order)
};

// A point of the plant in blocks from its foot's floor: x and z from the foot's middle, a voxel's middle half a voxel up.
F3 place(const Graph &graph, V v);

} // namespace flora::bones
