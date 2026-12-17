// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include "library/universe/worlds/gen/terra/terragen/src/out/atlas.h"
#include <map>
#include <vector>

namespace far {

struct TileKey;
struct Mesh;

/*
	The far view's tiling of an atlas planet (planning/sprint-32-atlas-lod.md):
	each region's own surface grid (a segment's, a cap's) as a quadtree, so a
	tile's cells are the atlas's cells, 2ᵏ×2ᵏ of them at level k, and at
	level 0 exactly the game's. A tile's key is its region (`face`: the
	grid's index in terragen::Atlas::grids), its level, and its place in the
	grid at that level, from the grid's low corner. Within a tile, as on the
	map, positions are in finest cells from the tile's corner, a cell centred
	on whole numbers; y is the layer. Geometry is the region's own chart
	(terragen::Atlas::at), so rows bend as the grid does.
*/
class Tiling
{
public:
	using Vec = terragen::Atlas::Vec;

	explicit Tiling(const terragen::Atlas &atlas);

	const terragen::Atlas &atlas() const { return m_atlas; }
	double radius() const { return m_atlas.params().radius; }

	// The coarsest tiles: each region with a surface as a row of squares
	// as wide as its grid's short side (a segment's grid is long and thin).
	// A square can still reach past its grid's far edge.
	const std::vector<TileKey> &roots() const { return m_roots; }
	// The level of a region's roots (its grid's index in the atlas: TileKey::face)
	s32 top(s32 face) const { return m_tops.at(face); }

	// The atlas cell a tile's cell stands for at the surface layer (a coarse
	// one's first fine cell: so each level reads a subset of what the finer
	// reads, and a coarse tile is the fine land thinned, the same pattern at
	// every level; its middle, each level's own reads, showed each level a
	// different land: sprint 153), (i, j) from the tile's corner.
	terragen::Atlas::Cell cell(const TileKey &key, s32 i, s32 j) const;
	// The atlas cell in the middle of a tile's cell: whether it's there (in its grid, on the planet) is decided by
	// this, as the seams between regions are laid out (by its first, a coarse cell's at a seam left holes)
	terragen::Atlas::Cell middle(const TileKey &key, s32 i, s32 j) const;

	// Whether a cell of a tile's region is inside the region's grid's box.
	bool inGrid(const TileKey &key, const terragen::Atlas::Cell &cell) const;
	// Whether any of a tile is in its region's grid (a quadtree's square
	// reaches past a grid that isn't).
	bool within(const TileKey &key) const;

	// A tile's position on the planet, from its centre.
	Vec point(const TileKey &key, double x, double y, double z) const;
	// A tile's middle at the sea: where its mesh is drawn from, and how far
	// it is. Both of the part of it in its grid (past the grid its chart
	// only carries on, somewhere else on the planet).
	Vec middle(const TileKey &key) const;
	// A tile's cells' corners ((TILE + 1)², x fastest, six each): where height 0 is, from its middle (middle()),
	// then how that moves a block up (the atlas's rows are rounded: not toward the planet's centre). Blocks. What
	// the GPU's boxes are placed by (tiles/boxes.h): a height h over a corner is its first three + h × its last.
	std::vector<float> corners(const TileKey &key) const;
	// How far across a tile is (blocks, along its diagonal at the sea).
	double diagonal(const TileKey &key) const;
	// A tile's mesh (far/mesh.h, flat in its cells) bent onto the planet:
	// each vertex at its place in the tile's region, round its middle (BS
	// units), its normal turned with it.
	void place(Mesh &mesh, const TileKey &key) const;

private:
	// The part of a tile in its grid: [x0, x1] × [z0, z1], finest cells from
	// the tile's corner (cell edges).
	struct Extent
	{
		double x0, x1, z0, z1;
	};
	Extent extent(const TileKey &key) const;

	const terragen::Atlas m_atlas;
	std::vector<TileKey> m_roots;
	std::map<s32, s32> m_tops; // each region's roots' level (top)
};

} // namespace far
