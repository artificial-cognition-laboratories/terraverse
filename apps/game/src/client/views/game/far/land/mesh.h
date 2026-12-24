// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <optional>

#include "src/client/views/game/far/bake/palette.h"
#include "src/engine/build/make/surface/terrain.h"
#include "src/client/views/game/far/land/resident.h"
#include "library/platform/base/irrlichttypes_bloated.h"
#include <CMeshBuffer.h>
#include <S3DVertex.h>
#include <unordered_map>
#include <vector>

namespace far {

// A tile as triangles: in blocks relative to the tile's origin, scaled by
// BS; vertex colours carry each face's colour and shade (as the near mesh's
// do in daylight). Split into parts that fit 16-bit indices, each within a
// quarter: a coarse tile standing in for one finer one is drawn only over it.
// A far tile's vertex: its first texture coordinate is its height over the sea
// (blocks), its second where it is in the tile's grid (finest cells from the
// tile's corner, x and z), so the far view knows which map block column it's in.
// (Vertex and TileBuffer: land/resident.h)

struct Mesh
{
	struct Part
	{
		std::vector<Vertex> vertices;
		std::vector<u16> indices;
		u8 quarter = 0; // which of the tile's children it lies in (TileKey's: bit 0 x, bit 1 z)
		u8 block = 0;   // which of its blocks (land/faces.h: blockOf), the quarter's one of
	};
	std::vector<Part> parts;
};

// A tile's mesh, flat: in the tile's own cells (a layout bends it onto its planet).
Mesh mesh(const Tile &tile, const Palette &palette);
// Only its plants, as mesh() makes them: where its land is stood as boxes on the GPU (tiles/boxes.h).
Mesh plantMesh(const Tile &tile, const Palette &palette);

// What a cell shows from straight above: its top block, or its liquid seen
// over it, lit as deep as the ground lies under it (as mesh() colours its top).
video::SColorf surface(const Cell &cell, const Palette &palette);
// A step's side as the near ground draws it: `rise` blocks high per block across, its topsoil's green
// on a gentle slope going down into its dirt on a steep one (content_mapblock: drawGround's risers).
video::SColorf topsoil(const Palette &palette, MapNode top, Face face, float rise);
// A liquid's top over ground of colour `floor`, `depth` blocks under it.
video::SColorf under(const Palette &palette, MapNode liquid, video::SColorf floor, s32 depth);

// A tile's mesh (flat in its cells) bent onto the planet by its tiling: each vertex at its place in the tile's
// region, round its middle (BS units), its normal turned with it.
void place(const Tiling &tiling, Mesh &mesh, const TileKey &key);

} // namespace far
