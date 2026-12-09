// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/land/relief.h"
#include "irr_ptr.h"
#include <CMeshBuffer.h>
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
	  shape (RGBA32F, SHAPE_W × SHAPE_H): rows 0..HIGH − 1 the relief's levels as
	        Relief lays them: r its heights, g its tops' colour, b its sides'
	        (0xRRGGBB, a float's exact), a the finest's blocks' grain (Grain:
	        top + side · Grain::SIDE; −1 none, and on coarser levels); rows CORNERS..
	        CORNERS + TILE its corners (rgb: Tiling::corners' first three), rows UPS..UPS + TILE their
	        ups (rgb: its last three); row RIM its rim
	        (texel t: r east, g west, b north, a south: Relief::rim); rows PLANTS..PLANTS + TILE − 1 its
	        finest cells' plants as the shader paints them (Relief::plants: paintedPlants)
	(The colours were a texture of their own: one texture a tile is one bind, and a material's fourth slot free.)
*/
class Boxes
{
public:
	static constexpr int SHAPE_W = Relief::WIDE, CORNERS = Relief::HIGH, UPS = CORNERS + TILE + 1, RIM = UPS + TILE + 1,
		PLANTS = RIM + 1, SHAPE_H = PLANTS + TILE;

	// The boxes every tile's drawn with: a cell's top and, each side, its wall down to its neighbour and its
	// skirt below that (alpha 0), each vertex saying which (far_globe_shader stands them by a tile's textures):
	//   position: its corner (x, z: 0..TILE) and its edge (y: 1 the upper, 0 the lower; a top's 1)
	//   normal: the face's way (a top's up); texture coords: its cell; colour's alpha: 255 a wall, 0 a skirt
	static irr_ptr<scene::SMeshBufferLightMap> grid();
	// The same in blocks of BLOCK × BLOCK cells, (i, j) the block, for a stand-in over a hole smaller than its
	// tile: only the blocks under the hole drawn (sprint 148: every stand-in a whole grid, a few dozen holes were
	// millions of vertices a frame)
	static constexpr s32 BLOCK = 8, BLOCKS = TILE / BLOCK;
	static irr_ptr<scene::SMeshBufferLightMap> block(s32 i, s32 j);

	// (grain: the blocks' textures' grain, none to wear none)
	static std::unique_ptr<Boxes> upload(
			video::IVideoDriver *driver, const Relief &relief, const std::vector<float> &corners, const Grain *grain);
	~Boxes();
	Boxes(const Boxes &) = delete;
	Boxes &operator=(const Boxes &) = delete;

	video::ITexture *shape() const { return m_shape; }
	// what its boxes can reach, round the tile's middle (BS): from its lowest top's skirt to its highest top
	const aabb3f &box() const { return m_box; }
	size_t bytes() const { return (size_t)SHAPE_W * SHAPE_H * 16; }

private:
	explicit Boxes(video::IVideoDriver *driver) : m_driver(driver) {}
	video::IVideoDriver *m_driver;
	video::ITexture *m_shape = nullptr;
	aabb3f m_box{ v3f(0) };
};

} // namespace far
