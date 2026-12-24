// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <IVideoDriver.h>
#include <array>
#include <vector>

namespace far {

struct Packed;

// A run of a mesh in the far arena drawn as one (IVideoDriver::drawFarIndirect's command, less its instance)
struct ArenaRun
{
	u32 count = 0;       // indices
	u32 first_index = 0; // in the arena's
	s32 base_vertex = 0;  // added to each index
};

/*
	A far tile's plants in the far arena (2026-12-23): its mesh's parts put there as the tile's installed, given back
	with it, and the runs that draw them, the whole tile's and each quarter's (what stands in behind a child not built
	yet: Choice::behind), with their bounds. The far view draws every tile's in a few calls (batch/batch.h). Main
	thread only.
*/
class Crowns
{
public:
	struct Opts
	{
		video::IVideoDriver *driver;
		const Packed &packed;
	};
	explicit Crowns(Opts o);
	~Crowns();
	Crowns(const Crowns &) = delete;
	Crowns &operator=(const Crowns &) = delete;

	const std::vector<ArenaRun> &whole() const { return m_whole; }
	const std::vector<ArenaRun> &quarter(int q) const { return m_quarters[q]; }
	// round the tile's middle, as its mesh was (none: an empty box at its middle)
	const aabb3f &box() const { return m_box; }
	const aabb3f &quarterBox(int q) const { return m_quarter_boxes[q]; }
	// each block's (land/faces.h: blockOf), and bounds: what's drawn and tested a block at a time (batch/seen.h)
	static constexpr int BLOCKS = 16;
	const std::vector<ArenaRun> &block(int k) const { return m_blocks[k]; }
	const aabb3f &blockBox(int k) const { return m_block_boxes[k]; }
	size_t bytes() const { return m_bytes; }

private:
	video::IVideoDriver *m_driver;
	std::vector<video::IVideoDriver::SNearRange> m_ranges;
	std::vector<ArenaRun> m_whole;
	std::array<std::vector<ArenaRun>, 4> m_quarters;
	aabb3f m_box{ v3f(0) };
	std::array<aabb3f, 4> m_quarter_boxes{ aabb3f(v3f(0)), aabb3f(v3f(0)), aabb3f(v3f(0)), aabb3f(v3f(0)) };
	std::array<std::vector<ArenaRun>, BLOCKS> m_blocks;
	std::vector<aabb3f> m_block_boxes = std::vector<aabb3f>(BLOCKS, aabb3f(v3f(0)));
	size_t m_bytes = 0;
};

} // namespace far
