// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/land/relief.h"
#include "src/client/views/game/far/batch/shapes.h"
#include "irr_ptr.h"
#include <CMeshBuffer.h>
#include <array>
#include <memory>
#include <vector>

namespace video { class IVideoDriver; class ITexture; }

namespace far {

class Grain;

/*
	A far tile's land as the GPU draws it (sprint 146): its Relief and where its
	cells' corners are, as one texture, made as the tile's installed and let go
	of with it. The far shader stands a box on every cell from it
	(far_globe_shader, farBoxes), one buffer of boxes for every tile (View).
	  shape (RGBA32F, SHAPE_W wide): rows 0..HIGH − 1 the relief's levels as
	        Relief lays them: r its heights, g its tops' colour, b its sides'
	        (0xRRGGBB, a float's exact), a the finest's blocks' grain (Grain:
	        top + side · Grain::SIDE; −1 none, and on coarser levels); rows CORNERS..
	        RIM − 1 its corners, two texels each, corner (i, j) at 2 · (j · (TILE + 1) + i) along them: its
	        place (rgb: Tiling::corners' first three), then its up (rgb: its last three); row RIM its rim
	        (texel t: r east, g west, b north, a south: Relief::rim); rows SMOOTH..
	        FACES − 1 its corners smooth, two texels each (tiles/smooth.h); rows FACES.. its faces, four
	        to a texel (Boxes::faces); then, if it has any, TILE rows of its finest cells' plants as the shader
	        paints them (Relief::plants: paintedPlants), and their canopy beside them (plants())
	(The colours were a texture of their own: one texture a tile is one bind, and a material's fourth slot free.)
	(2026-12-23: no longer a texture of its own, but a range of the shared shapes (batch/shapes.h), so every tile's drawn
	in a few calls)
*/
class Boxes
{
public:
	// (corners and ups two texels a corner, packed: a row a corner's row each, 33 of their 48 texels used, till
	// 2026-12-23. Plants last, and only where there are any: a sea's tiles had 32 rows of nothing)
	static constexpr int SHAPE_W = Relief::WIDE, CORNERS = Relief::HIGH,
		RIM = CORNERS + (2 * (TILE + 1) * (TILE + 1) + SHAPE_W - 1) / SHAPE_W, SMOOTH = RIM + 1,
		FACES = SMOOTH + (2 * (TILE + 1) * (TILE + 1) + SHAPE_W - 1) / SHAPE_W;
	// Beside the plants' rows (from column CANOPY_X, CANOPY_WIDE texels a row) each cell's canopy, a float each, four a
	// texel (cell j · TILE + i): bit (dy + 1) · 3 + dx + 1 a crown over the cell (i + dx, j + dy), so the shader's
	// light under the crowns is one read a pixel, not four (far_globe_shader: crownsOver, 2026-12-23)
	static constexpr int CANOPY_X = TILE, CANOPY_WIDE = SHAPE_W - TILE;
	static_assert(TILE * TILE / 4 <= CANOPY_WIDE * TILE, "a tile's canopy fits beside its plants' rows");

	// A cell's faces, each a quad: its top, a wall each side down to its neighbour, and a skirt each side hung below
	// that (toward the tile's edge, or a cell not there). A face is a code, cell · KINDS + kind (the cell j · TILE + i)
	enum Kind { TOP, WALLS = 1, SKIRTS = WALLS + 4, KINDS = SKIRTS + 4 }; // (walls and skirts east, west, north, south)
	static constexpr s32 MOST = TILE * TILE * KINDS;
	// The faces every tile's drawn from (sprint 164): MOST quads, slots the shader reads each tile's own faces into.
	// A tile lists only the faces it has (a wall where its neighbour's lower, a skirt at its edge), and draws that
	// many slots: every cell drawn with all nine, most of them squashed flat in the shader, the far view was its
	// vertices, ~37 000 a tile. A vertex's texture coords: its slot, and its corner (0..3)
	static irr_ptr<scene::SMeshBufferLightMap> faces();
	// Its faces in blocks of BLOCK × BLOCK cells, (i, j) the block, so a stand-in over a hole smaller than its tile
	// draws only the blocks under the hole (sprint 148: every stand-in whole, a few dozen holes were millions of
	// vertices a frame)
	static constexpr s32 BLOCK = 8, BLOCKS = TILE / BLOCK;
	// A run of its faces, drawn as one: from its `first`, `count` of them
	struct Run
	{
		u32 first, count;
	};
	Run all() const { return { 0, m_starts[BLOCKS * BLOCKS] }; }
	// Block (i, j)'s faces, and what they can reach (round the tile's middle, BS): what's drawn and tested a block at a
	// time (batch/seen.h: a box a block, so a gap in a near forest shows only what's behind it)
	Run block(s32 i, s32 j) const
	{
		const size_t k = (size_t)j * BLOCKS + i;
		return { m_starts[k], m_starts[k + 1] - m_starts[k] };
	}
	const aabb3f &blockBox(s32 i, s32 j) const { return m_block_boxes[(size_t)j * BLOCKS + i]; }
	// its faces by kind: tops, walls, skirts (what the far view's triangles go to, counted)
	const std::array<u32, 3> &kinds() const { return m_kinds; }
	// The runs under a hole (cells from the tile's corner: x0, z0, x1, z1), a row of blocks each
	std::vector<Run> under(const float (&hole)[4]) const;

	// The land as a smooth surface instead (sprint 166, far_smooth): a vertex at each of a tile's (TILE + 1)² corners
	// (texture coords: which), two triangles a cell, and a skirt hung under each edge (colour's alpha 0, the second
	// texture coords' x 1 at its foot). One for every tile, stood by its SMOOTH rows
	static irr_ptr<scene::SMeshBufferLightMap> smooth();
	// Whether it can be drawn smooth: every cell and corner of it there (a seam's tile has cells missing)
	bool whole() const { return m_whole; }

	// (grain: the blocks' textures' grain, none to wear none)
	// (smooth: its corners as a smooth tile reads them, smooth::texels)
	struct Opts
	{
		Shapes &shapes; // where its shape's put
		const Relief &relief;
		const std::vector<float> &corners;
		const std::vector<float> &smooth;
		const Grain *grain;
	};
	static std::unique_ptr<Boxes> upload(const Opts &o);
	~Boxes();
	Boxes(const Boxes &) = delete;
	Boxes &operator=(const Boxes &) = delete;

	// its shape's texels in the shared shapes (far_tiles.glsl: its record's shape)
	const Shapes::Range &shape() const { return m_shape; }
	// what its boxes can reach, round the tile's middle (BS): from its lowest top's skirt to its highest top
	const aabb3f &box() const { return m_box; }
	size_t bytes() const { return (size_t)SHAPE_W * m_high * 16; }
	// its plants' first row in its shape, −1 none (far_tiles.glsl: its record's)
	s32 plants() const { return m_plants; }

private:
	explicit Boxes(Shapes &shapes) : m_shapes(shapes) {}
	Shapes &m_shapes;
	Shapes::Range m_shape;
	bool m_whole = false;
	s32 m_plants = -1;
	u32 m_high = 0;                                    // its shape's rows: FACES, its faces', its plants'
	std::array<u32, BLOCKS * BLOCKS + 1> m_starts{};   // where each block's faces start, row by row, then their end
	aabb3f m_box{ v3f(0) };
	std::array<u32, 3> m_kinds{};
	std::vector<aabb3f> m_block_boxes = std::vector<aabb3f>(BLOCKS * BLOCKS, aabb3f(v3f(0))); // each block's, as m_box is the tile's
};

} // namespace far
