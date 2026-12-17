// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/tiles/coverage.h"
#include "library/platform/base/irrlichttypes_bloated.h"
#include <cstdint>
#include <map>
#include <set>
#include <unordered_set>

namespace video { class ITexture; class IVideoDriver; }
namespace planet { class Atlas; }

namespace far {

/*
	The near world's columns (far/coverage.h) as the far view's shader reads
	them: a small texture per region of the planet the near world reaches
	into, a texel a map block column of that region's grid, saying which
	blocks of it the near world draws. A far pixel in
	them is discarded, so the far land shows exactly where the near world
	doesn't: no circle, no overlap, no gap.

	A texel: which of the 32 blocks from `base` up (round the eye's) the near
	world has, a bit each, block `base` red's lowest bit, then green, blue,
	alpha; and every block above the highest, the air over its ground. A block
	out of them is the far view's.
*/
class Mask
{
public:
	// The near world's columns whose plants are drawn (x, z in map blocks): changes when `generation` does
	struct Planted
	{
		const std::unordered_set<v2s16> *columns = nullptr;
		uint64_t generation = 0;
	};
	struct Face
	{
		video::ITexture *texture;
		// its columns whose near plants are drawn, the same texels: where the far view's plants give way (any channel)
		video::ITexture *plants;
		int64_t i0, j0; // the grid cell that starts texel (0, 0)'s column
		u32 width, height; // texels
		s16 base;          // the block a texel's lowest bit is
	};

	Mask(video::IVideoDriver *driver, const planet::Atlas &atlas, int body);
	~Mask();
	Mask(const Mask &) = delete;
	Mask &operator=(const Mask &) = delete;

	// Made again when the near world's columns have changed, or the eye's moved
	// to another block's height.
	void update(const Coverage &coverage, const Planted &planted, s16 eye_block);
	// A region's (its grid in terragen::Atlas::grids, a far TileKey's face); none
	// where the near world isn't.
	const Face *face(int face) const;
	// Whether the near world has every map block column of cells [i0, i0 + span)² of a region's grid (a far tile's
	// square), each whole (its blocks unbroken, none waiting for its mesh: sprint 164): there its land is the near
	// world's, and a tile needn't be built for it (sprint 147). As of the last update.
	bool covers(int face, int64_t i0, int64_t j0, int64_t span) const;

private:
	void drop();

	video::IVideoDriver *m_driver;
	const planet::Atlas &m_atlas;
	const int m_body;
	uint64_t m_generation = UINT64_MAX, m_planted = UINT64_MAX;
	s16 m_eye_block = 0;
	std::map<int, Face> m_faces;
	// each region's columns the near world has, by map block of its grid (a column at cell i starts block
	// (i − phase) / MAP_BLOCKSIZE)
	struct Columns
	{
		int64_t phase_i = 0, phase_j = 0;
		std::set<std::pair<int64_t, int64_t>> blocks;
	};
	std::map<int, Columns> m_columns;
};

} // namespace far
