// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/land/faces.h"
#include <vector>

namespace far::faces {

// A crown voxel face's corners (blocks), wound as Builder::quad wants for face `f`, over the box
// [x0, x1] × [y0, y1] × [z0, z1] (a voxel's, or several merged)
void cornersOf(Face f, float x0, float x1, float y0, float y1, float z0, float z1, v3f (&out)[4]);

/*
	A tile's flat-lit crown faces gathered and drawn as few quads as they can be (2026-12-23): faces side by side on
	one plane, alike in all their mesh carries (colour, light at every corner, quarter, the ground under them), become
	one rectangle, as greedy meshing does. A far forest was millions of voxel faces a frame, most of a crown's top one
	colour. Only faces lit flat and evenly: a rounded face's normals, or a creased one's corners, differ, and stay its own.
*/
class PlantMerge
{
public:
	struct Face
	{
		far::Face f;
		s32 i = 0, j = 0, y = 0; // its voxel: its cell and its height (blocks)
		u8 block = 0; // (Builder's: a face merged only with its own block's)
		s32 cell_at = -1;
		float floor = 0;     // its cell's ground (Builder::plant_floor)
		video::SColorf colour;
		float lit = 1;       // at every corner
	};

	void add(const Face &face) { m_faces.push_back(face); }
	// Every face gathered, merged, into `b`; `cell` the tile's cells' size (blocks)
	void emit(Builder &b, s32 cell);

private:
	std::vector<Face> m_faces;
};

} // namespace far::faces
