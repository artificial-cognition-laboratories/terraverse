// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/fauna/faunagen/src/body/quad.h"
#include "library/universe/entities/fauna/faunagen/src/rig/pose.h"
#include "library/universe/entities/fauna/faunagen/src/rig/rig.h"
#include <vector>

/*
	A creature as the world's blocks are made: cubes of one grain, painted
	cube by cube. Its shape is its bones' rounds blended where they join
	(each bone's girths, never thinner than two cubes, an ear's one), cut
	into cubes once, standing.

	Each bone has cubes of its own, laid along it (its head a clean block
	along its skull, a leg a column), the torso's together on the body's
	grid so it has no seams; each is the shape's where the bone is the one
	nearest, and all of the bone's own round besides, so neighbours overlap
	at their joint and a bent one is never holed. Posed, a bone's cubes turn
	as one piece, but for the corners near a joint, which go part way with
	the bone across it (by how near they are): the body bends as one skin
	(its torso's sections never step against each other), and stays blocks.
	Each corner is shaded by the body round it, darker in a crease, as the
	world's blocks are.
*/
namespace fauna {

class Model
{
public:
	struct Opts
	{
		const Rig &rig;
		const Coat &coat;
		float grain; // a cube's side, m (the world's sixteenth: 1/16), for a creature its size
	};
	explicit Model(Opts opts);

	// Its faces, each bone's cubes where `pose` has it.
	std::vector<Quad> quads(const Pose &pose) const;
	size_t cubes() const { return m_cubes; }
	float grain() const { return m_grain; } // its cubes' side, m (grainFor)

	// A corner: in the frames of the bones it goes with, each with its weight (the first its own bone's)
	struct Corner
	{
		std::array<int, 3> bone;
		std::array<float, 3> weight; // summing to 1; unused ones 0
		std::array<v3f, 3> at;
	};
	struct Face
	{
		int bone;
		std::array<Corner, 4> corners;
		v3f normal; // in its bone's frame
		std::array<uint32_t, 4> colour; // each corner's, shaded
	};

private:
	float m_grain;
	std::vector<Face> m_faces; // by bone
	size_t m_cubes = 0;
};

// The side of a creature's cubes, m: `grain` (the world's), halved for one too small to read in it (a dozen cubes
// along it at least, but no finer than an eighth of it), as a sprite artist draws each creature at a size it reads at.
float grainFor(const Rig &rig, float grain);

// Where a rig's bones are standing still on flat ground: what it's modelled in.
Pose standing(const Rig &rig);

} // namespace fauna
