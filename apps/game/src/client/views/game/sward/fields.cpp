// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/sward/fields.h"
#include "library/platform/trace/trace.h"
#include "src/client/render/map/clientmap.h"
#include "src/client/world/frame/budget.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/client/render/map/mesh/mapblock_mesh.h"
#include "src/engine/platform/util/math/numeric.h"
#include <algorithm>

namespace sward {

namespace {

const size_t BATCH = 16;                 // blocks handed to the worker at once, the nearest
constexpr u64 SCAN_EACH_FRAME_US = 500;  // a frame's time for the scan, at most

} // namespace

void Fields::scan(ClientMap &map, v3f camera, float reach)
{
	TF_ZONE("Grass scan");
	if (!m_scan.on) {
		m_scan = Scan{};
		m_scan.on = true;
		// (every block loaded: a mesh draws a cell of the mesh grid, held by its first block alone)
		map.getBlocksWithMeshes(m_scan.blocks, ClientMap::Held::Loaded);
		m_scan.camera = camera;
		m_scan.reach = reach;
		for (auto &[bp, kept] : m_kept)
			kept.seen = false;
	}
	static const std::string SCANNING = "grass scanned";
	frame::Slice slice = o.budget.slice(SCANNING, SCAN_EACH_FRAME_US);
	for (; m_scan.next < m_scan.blocks.size(); m_scan.next++) {
		if (!slice.more())
			return;
		visit(map, m_scan.blocks[m_scan.next]);
	}
	for (auto it = m_kept.begin(); it != m_kept.end();) {
		if (it->second.seen) {
			++it;
			continue;
		}
		m_asked.erase(it->first);
		if (!it->second.laid[0].empty() || !it->second.laid[1].empty())
			m_generation++;
		it = m_kept.erase(it);
	}
	m_scan.on = false;
}

// A block of the scan's: its swards queued to be laid if they're stale
void Fields::visit(ClientMap &map, v3s16 bp)
{
	const float most = (m_scan.reach + MAP_BLOCKSIZE) * (m_scan.reach + MAP_BLOCKSIZE);
	const v3f middle = intToFloat(bp * MAP_BLOCKSIZE + MAP_BLOCKSIZE / 2, 1);
	if ((middle - m_scan.camera).getLengthSQ() > most)
		return;
	MapBlock *block = map.getBlockNoCreateNoEx(bp);
	if (!block)
		return;
	// (its mesh is the first block's of its cell of the mesh grid, drawing them all: its small plants are in it)
	const MapBlock *owner = o.grid.isMeshPos(bp) ? block : map.getBlockNoCreateNoEx(o.grid.getMeshPos(bp));
	const MapBlockMesh *mesh = owner ? owner->mesh.get() : nullptr;
	const u16 made = owner ? owner->meshes_made : 0;
	static const std::vector<Herb> NONE;
	const std::vector<Herb> &herbs = mesh ? mesh->herbs() : NONE;
	if (block->m_swards.empty() && herbs.empty())
		return;
	Kept &kept = m_kept[bp];
	kept.seen = true;
	if (kept.mesh == mesh && kept.made == made)
		return;
	kept.mesh = mesh;
	kept.made = made;
	Swards swards;
	swards.reserve(block->m_swards.size());
	// (each with the small plant on it, whose cell the grass keeps clear of; one in the block over at its top)
	block->m_swards.each([&](v3s16 rel, const Sward &s) {
		const v3s16 foot = bp * MAP_BLOCKSIZE + rel + v3s16(0, 1, 0);
		const MapBlock *in = getNodeBlockPos(foot) == bp ? block : map.getBlockNoCreateNoEx(getNodeBlockPos(foot));
		const sprig::Sprig *p = in ? in->m_sprigs.get(foot - getNodeBlockPos(foot) * MAP_BLOCKSIZE) : nullptr;
		swards.push_back(Lay::Ground{ rel, s, p ? std::optional<sprig::Sprig>(*p) : std::nullopt });
	});
	// (a mesh drawing several blocks hands each its own)
	std::vector<Herb> mine;
	for (const Herb &h : herbs)
		if (getNodeBlockPos(h.stand) == bp)
			mine.push_back(h);
	m_asked[bp] = Ask{ mesh, made, std::move(swards), std::move(mine) };
}

void Fields::step(ClientMap &map, v3f camera)
{
	if (!m_runner.idle())
		return; // (still laying: taken in when it's done)
	m_runner.wait();
	TF_ZONE("Grass laid: taken");
	for (Job &job : m_jobs) {
		const auto it = m_kept.find(job.bp);
		// (only as of the mesh it still has: one remeshed since is asked again)
		if (it == m_kept.end() || it->second.mesh != job.ask.mesh || it->second.made != job.ask.made)
			continue;
		it->second.laid = std::move(job.laid);
		it->second.changed = ++m_generation;
	}
	m_jobs.clear(); // (the blocks they held let go here, on the main thread)
	if (m_asked.empty())
		return;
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
	const Lay lay({ .ndef = o.ndef, .atlas = map.getAtlas(), .forests = o.forests });
	m_runner.start([this, lay] {
		TF_ZONE("Grass laid");
		for (Job &job : m_jobs) {
			job.laid[(int)Kind::Grass] = lay.block(job.bp, job.ask.swards, job.around);
			job.laid[(int)Kind::Herbs] = lay.herbs(job.bp, job.ask.herbs, job.around);
			job.around.shed();
		}
	});
}

const std::vector<Tuft> *Fields::block(Kind kind, v3s16 bp) const
{
	const auto it = m_kept.find(bp);
	return it == m_kept.end() ? nullptr : &it->second.laid[(int)kind];
}

} // namespace sward
