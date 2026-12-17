// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/graph/graph.h"
#include <vector>

/*
	A plant's stems as square beams: each straight run of an axis one beam,
	as thick as the axis is where the run starts, run on past each end by
	its half-width so bends close. Fixed point, in the plant's voxels: the
	thick ones are cut into the map as wood (what's mined), so every machine
	must cut the same; the mesh draws the rest.

	A beam's cross-section is square, turned about its way by `side`
	(basis(), shared with whoever cuts or draws it).
*/
namespace flora {

struct Beam
{
	V from, to; // its ends' middles, already run on
	V way, side, up; // units: along it, and its two faces' normals
	terragen::fix half; // its half-width, voxels
	Part part;
	int32_t axis;        // the axis it's a run of
	int32_t first, last; // which of the axis's points it runs between (0 its start, k its k-th point)
};

std::vector<Beam> beams(const Graph &graph);

// Whether a beam's thick enough to be the world's (cut into the map), or only drawn: a sixteenth of a block either side.
bool solid(const Beam &beam, int32_t grain);

} // namespace flora
