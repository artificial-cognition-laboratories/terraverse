// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/batch/crowns.h"
#include "src/client/views/game/far/tiles/workers.h"

namespace far {

Crowns::Crowns(Opts o) :
	m_driver(o.driver)
{
	const Packed &packed = o.packed;
	std::array<bool, 4> boxed{};
	bool any = false;
	for (size_t p = 0; p < packed.parts.size(); p++) {
		const Packed::Part &part = packed.parts[p];
		if (part.vertices.empty() || part.indices.empty())
			continue;
		const video::IVideoDriver::SNearRange range =
				m_driver->putFar(part.vertices.data(), (u32)part.vertices.size(), part.indices.data(), (u32)part.indices.size());
		m_ranges.push_back(range);
		m_bytes += part.vertices.size() * sizeof(video::S3DVertexPacked) + part.indices.size() * sizeof(u16);
		const ArenaRun run{ (u32)part.indices.size(), range.index, (s32)range.vertex };
		m_whole.push_back(run);
		if (any)
			m_box.addInternalBox(packed.boxes[p]);
		else
			m_box = packed.boxes[p];
		any = true;
		if (packed.merged) {
			// (one part: each quarter a run of its indices, over its vertices: Packed::ranges)
			for (int q = 0; q < 4; q++) {
				const Packed::Range &r = packed.ranges[q];
				if (r.v1 == r.v0)
					continue;
				m_quarters[q].push_back({ r.i1 - r.i0, range.index + r.i0, (s32)range.vertex });
				m_quarter_boxes[q] = packed.quarterBoxes[q];
			}
			for (int k = 0; k < BLOCKS; k++) {
				const Packed::Range &r = packed.blockRanges[k];
				if (r.i1 == r.i0)
					continue;
				m_blocks[k].push_back({ r.i1 - r.i0, range.index + r.i0, (s32)range.vertex });
				m_block_boxes[k] = packed.blockBoxes[k];
			}
		} else {
			const int q = part.quarter;
			m_quarters[q].push_back(run);
			const int k = part.block;
			if (m_blocks[k].empty())
				m_block_boxes[k] = packed.boxes[p];
			else
				m_block_boxes[k].addInternalBox(packed.boxes[p]);
			m_blocks[k].push_back(run);
			if (boxed[q])
				m_quarter_boxes[q].addInternalBox(packed.boxes[p]);
			else
				m_quarter_boxes[q] = packed.boxes[p];
			boxed[q] = true;
		}
	}
}

Crowns::~Crowns()
{
	for (const auto &range : m_ranges)
		m_driver->freeFar(range);
}

} // namespace far
