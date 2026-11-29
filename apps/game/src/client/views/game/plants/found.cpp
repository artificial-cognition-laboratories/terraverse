// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/plants/found.h"
#include "library/trace/trace.h"
#include "src/client/render/map/clientmap.h"
#include "src/client/views/game/sky/atlas_view.h"
#include "src/shared/base/constants.h"
#include "src/shared/map/block/mapblock.h"
#include "src/shared/util/math/numeric.h"
#include <algorithm>

namespace plants {

namespace {

// blocks handed to the worker at once: the nearest, so what's near comes first and a job's never long
const size_t BATCH = 32;

} // namespace

void Found::scan(ClientMap &map, v3f camera, float range, float whole)
{
	TF_ZONE("Plants scan");
	for (auto &[bp, kept] : m_kept)
		kept.seen = false;
	std::vector<v3s16> blocks;
	map.getBlocksWithMeshes(blocks);
	const float most = (range + MAP_BLOCKSIZE) * (range + MAP_BLOCKSIZE);
	const float near = (whole + MAP_BLOCKSIZE) * (whole + MAP_BLOCKSIZE);
	for (const v3s16 &bp : blocks) {
		const v3f middle = intToFloat(bp * MAP_BLOCKSIZE + MAP_BLOCKSIZE / 2, 1);
		if ((middle - camera).getLengthSQ() > most)
			continue; // (not break: they may not be nearest first, and a block not seen is forgotten)
		MapBlock *block = map.getBlockNoCreateNoEx(bp);
		if (!block)
			continue;
		Kept &kept = m_kept[bp];
		kept.seen = true;
		// its small plants only once they'd be drawn: each reads the ground under it, and far off there are thousands
		const bool whole_here = (middle - camera).getLengthSQ() <= near;
		if (kept.mesh == block->mesh && kept.made == block->meshes_made && (!whole_here || kept.whole))
			continue;
		kept.mesh = block->mesh;
		kept.made = block->meshes_made;
		kept.whole = whole_here;
		Plants plants;
		block->m_sprigs.each([&](v3s16 rel, const sprig::Sprig &s) {
			if (whole_here || s.crown())
				plants.push_back({ rel, s });
		});
		// its trees first: quick (no ground to read under them), and while they're missing the far view's are gone too
		std::stable_partition(plants.begin(), plants.end(), [](const auto &p) { return p.second.crown(); });
		if (plants.empty()) {
			kept.standing.clear();
			kept.waiting = false;
			m_asked.erase(bp);
			continue;
		}
		m_asked[bp] = Ask{ block->mesh, block->meshes_made, std::move(plants) };
		kept.waiting = true;
	}
	for (auto it = m_kept.begin(); it != m_kept.end();) {
		if (it->second.seen) {
			++it;
			continue;
		}
		m_asked.erase(it->first);
		it = m_kept.erase(it);
	}
	gather(camera, whole);
}

void Found::step(ClientMap &map, v3f camera, float whole)
{
	if (!m_runner.idle())
		return; // (still placing: taken in when it's done)
	m_runner.wait(); // (what it threw, if it did)
	TF_ZONE("Plants placed: taken");
	bool taken = false;
	for (Job &job : m_jobs) {
		const auto it = m_kept.find(job.bp);
		// (only as of the mesh it still has: one remeshed since is asked again)
		if (it == m_kept.end() || it->second.mesh != job.ask.mesh || it->second.made != job.ask.made)
			continue;
		it->second.standing = std::move(job.placed);
		it->second.waiting = m_asked.count(job.bp) > 0;
		taken = true;
	}
	m_jobs.clear(); // (the blocks they held let go here, on the main thread)
	if (taken)
		gather(camera, whole);
	if (m_asked.empty())
		return;
	// the nearest asked, with the blocks round each held
	std::vector<v3s16> order;
	order.reserve(m_asked.size());
	for (const auto &[bp, ask] : m_asked)
		order.push_back(bp);
	const v3s16 at = floatToInt(camera, 1);
	const size_t n = std::min(BATCH, order.size());
	std::partial_sort(order.begin(), order.begin() + n, order.end(), [&](v3s16 a, v3s16 b) {
		return (a * MAP_BLOCKSIZE - at).getLengthSQ() < (b * MAP_BLOCKSIZE - at).getLengthSQ();
	});
	for (size_t i = 0; i < n; i++) {
		const auto it = m_asked.find(order[i]);
		m_jobs.push_back(Job{ order[i], std::move(it->second), blocks::Around::of(map, order[i]), {} });
		m_asked.erase(it);
	}
	const Place place({ /*ndef*/ o.ndef, /*atlas*/ map.getAtlas() });
	m_runner.start([this, place] {
		TF_ZONE("Plants placed");
		for (Job &job : m_jobs)
			job.placed = place.block(job.bp, job.ask.plants, job.around);
	});
}

std::vector<v3s16> Found::done() const
{
	std::vector<v3s16> out;
	for (const auto &[bp, kept] : m_kept)
		if (!kept.waiting)
			out.push_back(bp);
	return out;
}

std::vector<v3s16> Found::left() const
{
	std::vector<v3s16> out;
	for (const auto &[bp, kept] : m_kept)
		if (kept.waiting)
			out.push_back(bp);
	return out;
}

// Every kept block's plants that are drawn: its trees, and its small plants near enough
void Found::gather(v3f camera, float whole)
{
	const float whole_most = whole * whole;
	m_standing.clear();
	m_generation++;
	for (const auto &[bp, kept] : m_kept)
		for (const Standing &p : kept.standing)
			if (p.sprig.crown() || (intToFloat(p.foot, 1) - camera).getLengthSQ() <= whole_most)
				m_standing.push_back(p);
}

std::optional<core::matrix4> Found::worldOf(const Standing &p, ClientMap &map, v3s16 offset)
{
	const std::optional<core::matrix4> block = blockWorld(p.block, map, offset);
	if (!block)
		return std::nullopt;
	return *block * p.local;
}

std::optional<core::matrix4> Found::blockWorld(v3s16 bp, ClientMap &map, v3s16 offset)
{
	core::matrix4 block;
	if (AtlasView *atlas = map.atlasView()) {
		const core::matrix4 *world = atlas->transform(bp);
		if (!world)
			return std::nullopt;
		block = *world;
	} else
		block.setTranslation(intToFloat(bp * MAP_BLOCKSIZE - offset, BS));
	return block;
}

} // namespace plants
