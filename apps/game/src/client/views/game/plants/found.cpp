// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/plants/found.h"
#include "src/engine/build/define/content/nodemetadata.h"
#include "src/engine/runtime/game/picked/picked.h"
#include "library/platform/trace/trace.h"
#include "src/client/world/frame/budget.h"
#include "src/client/render/map/clientmap.h"
#include "src/client/views/game/sky/atlas_view.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/platform/util/math/numeric.h"
#include <algorithm>
#include <chrono>

namespace plants {

namespace {

// blocks handed to the worker at once: the nearest, so what's near comes first and a job's never long
const size_t BATCH = 32;
// a frame's time for the scan, at most
constexpr u64 SCAN_EACH_FRAME_US = 1000;

u64 keyOf(Map &map, v3s16 bp);

} // namespace

void Found::scan(ClientMap &map, v3f camera, float range, float whole)
{
	TF_ZONE("Plants scan");
	if (!m_scan.on) {
		m_scan = Scan{};
		m_scan.on = true;
		map.getBlocksWithMeshes(m_scan.blocks, ClientMap::Held::Loaded);
		m_scan.camera = camera;
		m_scan.range = range;
		m_scan.whole = whole;
		for (auto &[bp, kept] : m_kept)
			kept.seen = false;
	}
	// a share a frame (all at once, 4–11 ms the frames it ran, four times a second): the blocks looked at so far kept
	static const std::string SCANNING = "plants scanned";
	frame::Slice slice = o.budget.slice(SCANNING, SCAN_EACH_FRAME_US);
	for (; m_scan.next < m_scan.blocks.size(); m_scan.next++) {
		if (!slice.more()) // (each block: one's plants can be a ms to read)
			return;
		visit(map, m_scan.blocks[m_scan.next]);
	}
	for (auto it = m_kept.begin(); it != m_kept.end();) {
		if (it->second.seen) {
			++it;
			continue;
		}
		m_asked.erase(it->first);
		if (!it->second.standing.empty())
			m_generation++;
		it = m_kept.erase(it);
	}
	m_scan.on = false;
}

// A block of the scan's: its plants queued to be placed if they're stale
void Found::visit(ClientMap &map, v3s16 bp)
{
	const float most = (m_scan.range + MAP_BLOCKSIZE) * (m_scan.range + MAP_BLOCKSIZE);
	const float near = (m_scan.whole + MAP_BLOCKSIZE) * (m_scan.whole + MAP_BLOCKSIZE);
	const v3f middle = intToFloat(bp * MAP_BLOCKSIZE + MAP_BLOCKSIZE / 2, 1);
	// (by how far across, not how far: the far view gives up a column's crowns whole, Draw::plant, and from high up a
	// column's air was found and its ground, out of reach below, wasn't, so it stood bare, sprint 178)
	const v3f across(middle.X - m_scan.camera.X, 0, middle.Z - m_scan.camera.Z);
	if (across.getLengthSQ() > most)
		return; // (not a stop: they may not be nearest first, and a block not seen is forgotten)
	MapBlock *block = map.getBlockNoCreateNoEx(bp);
	if (!block)
		return;
	// (most blocks have no plants, and never had: nothing to key, nothing kept)
	if (block->m_sprigs.empty() && !m_kept.count(bp))
		return;
	Kept &kept = m_kept[bp];
	kept.seen = true;
	// its small plants only once they'd be drawn: each reads the ground under it, and far off there are thousands
	const bool whole_here = (middle - m_scan.camera).getLengthSQ() <= near;
	const u64 key = keyOf(map, bp);
	if (kept.key == key && (!whole_here || kept.whole))
		return;
	kept.key = key;
	kept.whole = whole_here;
	Plants plants;
	block->m_sprigs.each([&](v3s16 rel, const sprig::Sprig &s) {
		if (!whole_here && !s.crown())
			return;
		// (what's been picked of it, kept at its foot, read once here: sprint 178)
		const NodeMetadata *meta = block->m_node_metadata.get(rel);
		plants.push_back({ rel, s, meta ? picked::text(picked::read(meta->getString(picked::KEY))) : "" });
	});
	// its trees first: quick (no ground to read under them), and while they're missing the far view's are gone too
	std::stable_partition(plants.begin(), plants.end(), [](const Rooted &p) { return p.sprig.crown(); });
	if (plants.empty()) {
		if (!kept.standing.empty())
			kept.changed = ++m_generation;
		kept.standing.clear();
		kept.waiting = false;
		m_asked.erase(bp);
		return;
	}
	m_asked[bp] = Ask{ key, std::move(plants) };
	kept.waiting = true;
}

void Found::step(ClientMap &map, v3f camera)
{
	if (!m_runner.idle())
		return; // (still placing: taken in when it's done)
	m_runner.wait(); // (what it threw, if it did)
	TF_ZONE("Plants placed: taken");
	for (Job &job : m_jobs) {
		const auto it = m_kept.find(job.bp);
		// (only as of what it still holds: one changed since is asked again)
		if (it == m_kept.end() || it->second.key != job.ask.key)
			continue;
		it->second.standing = std::move(job.placed);
		it->second.changed = ++m_generation;
		it->second.waiting = m_asked.count(job.bp) > 0;
	}
	{
		TF_ZONE("Plants placed: let go");
		m_jobs.clear(); // (the blocks they held let go here, on the main thread)
	}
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
	TF_ZONE("Plants placed: handed");
	for (size_t i = 0; i < n; i++) {
		const auto it = m_asked.find(order[i]);
		m_jobs.push_back(Job{ order[i], std::move(it->second), blocks::Around::of(map, order[i]), {} });
		m_asked.erase(it);
	}
	const Place place({ .ndef = o.ndef, .atlas = map.getAtlas(), .forests = &o.forests });
	m_runner.start([this, place] {
		TF_ZONE("Plants placed");
		for (Job &job : m_jobs) {
			job.placed = place.block(job.bp, job.ask.plants, job.around);
			job.around.shed(); // (only its blocks left for the main thread)
		}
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

const std::vector<Standing> &Found::all()
{
	if (m_all_of == m_generation)
		return m_all;
	m_all_of = m_generation;
	m_all.clear();
	for (const auto &[bp, kept] : m_kept)
		m_all.insert(m_all.end(), kept.standing.begin(), kept.standing.end());
	return m_all;
}

const std::vector<Standing> *Found::block(v3s16 bp) const
{
	const auto it = m_kept.find(bp);
	return it == m_kept.end() ? nullptr : &it->second.standing;
}

const Standing *Found::at(v3s16 foot) const
{
	if (const std::vector<Standing> *standing = block(getNodeBlockPos(foot)))
		for (const Standing &p : *standing)
			if (p.foot == foot)
				return &p;
	return nullptr;
}

std::vector<Standing> Found::near(const std::vector<v3f> &points, float reach) const
{
	std::vector<v3s16> blocks;
	for (const v3f &p : points) {
		const v3s16 lo = getNodeBlockPos(floatToInt(p - v3f(reach), 1)), hi = getNodeBlockPos(floatToInt(p + v3f(reach), 1));
		for (s16 x = lo.X; x <= hi.X; x++)
			for (s16 y = lo.Y; y <= hi.Y; y++)
				for (s16 z = lo.Z; z <= hi.Z; z++)
					blocks.emplace_back(x, y, z);
	}
	std::sort(blocks.begin(), blocks.end(), [](v3s16 a, v3s16 b) { return std::tie(a.X, a.Y, a.Z) < std::tie(b.X, b.Y, b.Z); });
	blocks.erase(std::unique(blocks.begin(), blocks.end()), blocks.end());
	std::vector<Standing> out;
	for (const v3s16 &bp : blocks)
		if (const std::vector<Standing> *standing = block(bp))
			out.insert(out.end(), standing->begin(), standing->end());
	return out;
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

namespace {

// What a block's plants are placed by, as a number that changes with it: its contents and those of the blocks round it
// it reads the ground of (blocks::Around), a missing one's as itself (sprint 181: a neighbour's arriving may move a
// plant at its edge onto its floor)
u64 keyOf(Map &map, v3s16 bp)
{
	u64 key = 0xcbf29ce484222325ull;
	const v3s16 reach(blocks::Around::SIDE, blocks::Around::UP, blocks::Around::SIDE);
	for (s16 y = -reach.Y; y <= reach.Y; y++)
		for (s16 z = -reach.Z; z <= reach.Z; z++)
			for (s16 x = -reach.X; x <= reach.X; x++) {
				const MapBlock *b = map.getBlockNoCreateNoEx(bp + v3s16(x, y, z));
				key = (key ^ (b ? (u64)b->changes : 0xffffffffffull)) * 0x100000001b3ull;
			}
	return key;
}

} // namespace

} // namespace plants
