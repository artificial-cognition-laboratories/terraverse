// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/sim/water/flat.h"
#include "library/trace/trace.h"
#include "src/client/world/frame/budget.h"
#include "src/client/world/sim/water/grid.h"
#include "src/client/world/sim/water/faces.h"
#include "src/client/world/sim/water/parts.h"
#include "src/client/world/sim/water/snapshot.h"
#include "src/client/views/game/water/liquidlook.h"
#include "src/client/render/map/clientmap.h"
#include "library/matter/fill/fill.h"
#include "library/geometry/shape/shape.h"
#include "src/shared/game/content/nodedef.h"
#include "src/shared/game/items/itemgroup.h"
#include "src/shared/map/block/mapblock.h"
#include <CMeshBuffer.h>
#include <IVideoDriver.h>
#include <algorithm>
#include <cmath>

namespace liquids {

namespace {
const float GLIDE = 4;         // per s: how fast a shown level closes on its fill (a quarter-second's ease)
const float SETTLED = 0.002;   // of its room: close enough to stop gliding
const float RELIGHT = 2;       // s between drawing again by the day's light
const int PER_FRAME = 6;       // blocks drawn again by the day's light in a frame (no hitch)
const float BLOCK_REACH = MAP_BLOCKSIZE * 0.8660254f; // a block's half diagonal (nodes)
const u8 ALPHA = u8(look::ALPHA * 255 + 0.5f);
// So much a frame of the main thread's, for taking the snapshots builds are made from; the rest wait for the next
// (a river rising rebuilt 98 blocks in one frame)
const s64 HURRIED_US = 500, BUDGET_US = 1000;
const s64 TAKE_US = 1000; // blocks taken in a frame, at most (a sea's block looks at every node: dozens arriving were 40 ms)

} // namespace

Flat::Flat(Opts o) :
	m_ndef(o.ndef), m_grid(o.grid), m_budget(o.budget),
	m_faces({ /*ndef*/ o.ndef })
{}

Flat::~Flat()
{
	m_runner.wait();
	dropJobs();
	for (auto &[pos, b] : m_blocks)
		if (b.mesh)
			b.mesh->drop();
}

bool Flat::begin(const std::unordered_set<v3s16> &changed, const std::unordered_set<v3s16> &ground, ClientMap &map,
		const HeldWater &held, v3f camera, u32 daynight, float dtime)
{
	m_camera = camera;
	m_held = held;
	const Rivers &rivers = *held.rivers;
	m_range = map.getControl().range_all ? INFINITY : map.getControl().wanted_range;
	m_rebuild.clear();
	{
		TF_ZONE("Water: flat, taken");
		for (v3s16 bp : ground)
			m_to_take[bp] = true;
		for (v3s16 bp : changed)
			m_to_take.try_emplace(bp, false);
		// nearest first, the blocks round each held for the thread (sprint 138: looked at here, a block of sea was up to
		// 8 ms); what was handed last frame taken in first, so no more than a frame's share's ever waiting
		if (m_takes.empty()) {
			std::vector<std::pair<float, v3s16>> order;
			order.reserve(m_to_take.size());
			for (const auto &[bp, g] : m_to_take)
				order.emplace_back((intToFloat(bp * MAP_BLOCKSIZE, 1) - camera).getLengthSQ(), bp);
			std::sort(order.begin(), order.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
			static const std::string TAKING = "water taken";
			frame::Slice slice = m_budget.slice(TAKING, TAKE_US);
			for (const auto &[far, bp] : order) {
				if (!slice.more())
					break;
				const auto it = m_to_take.find(bp);
				const bool g = it->second;
				m_to_take.erase(it);
				const auto had = m_blocks.find(bp);
				if (!map.getBlockNoCreateNoEx(bp)) {
					// (gone: what it showed let go of)
					if (had != m_blocks.end()) {
						had->second.nodes.clear();
						forgetIfDry(bp);
					}
					continue;
				}
				m_takes.push_back(Take{ bp, g, had != m_blocks.end() ? had->second.nodes : std::unordered_map<u16, Shown>{},
						std::make_unique<Region>(Region::Opts{ /*map*/ map, /*held*/ held,
								/*low*/ bp - v3s16(1, 2, 1), /*high*/ bp + v3s16(1, 2, 1) }),
						{} });
			}
		}
		trace::count("Water: flat blocks to take [#]", (double)m_to_take.size(), trace::Fold::Last);
	}
	// drawn again by the day's light only when it's changed (each 2 s it cost ms for nothing)
	m_relight -= dtime;
	const bool relight = m_relight <= 0 && daynight != m_daynight;
	if (m_relight <= 0) {
		m_relight = RELIGHT;
		m_daynight = daynight;
	}
	const float step = std::min(1.0f, GLIDE * dtime);
	// (whether its block's still loaded, asked twice a second: each block of it a lookup a frame was a share of the
	// main thread's; one gone draws a moment longer)
	m_unload_check -= dtime;
	const bool check = m_unload_check <= 0;
	if (check)
		m_unload_check = UNLOAD_EVERY;
	TF_ZONE("Water: flat, each block"); // (glided, unloaded let go, risen)
	for (auto it = m_blocks.begin(); it != m_blocks.end();) {
		Block &b = it->second;
		// unloaded: let it go
		if (check && !map.getBlockNoCreateNoEx(it->first)) {
			if (b.mesh)
				b.mesh->drop();
			m_relit.erase(it->first);
			m_reflat.erase(it->first);
			it = m_blocks.erase(it);
			continue;
		}
		if (b.gliding) {
			b.gliding = false;
			for (auto n = b.nodes.begin(); n != b.nodes.end();) {
				Shown &s = n->second;
				s.level += (s.target - s.level) * step;
				if (std::fabs(s.target - s.level) <= SETTLED)
					s.level = s.target;
				else
					b.gliding = true;
				if (s.level <= 0 && s.target <= 0)
					n = b.nodes.erase(n);
				else
					++n;
			}
			m_rebuild.insert(it->first);
		}
		if (b.nodes.empty() && !b.gliding) {
			// (drained away: as forgetIfDry, in the walk)
			if (b.mesh)
				b.mesh->drop();
			m_relit.erase(it->first);
			m_reflat.erase(it->first);
			it = m_blocks.erase(it);
			continue;
		}
		if (relight && !b.nodes.empty())
			m_relit.insert(it->first);
		// its river risen or fallen (sprint 115): its held water drawn there
		auto r = rivers.find(it->first);
		const float rise = r == rivers.end() ? 0 : r->second.rise / 16.0f;
		if (rise != b.rise) {
			b.rise = rise;
			// (its rise is blended into the blocks round it: liquids::riseAt)
			for (s16 dz = -1; dz <= 1; dz++)
				for (s16 dx = -1; dx <= 1; dx++)
					for (s16 dy = -1; dy <= 1; dy++)
						m_rebuild.insert(it->first + v3s16(dx, dy, dz));
		}
		++it;
	}
	// by the day's light, and as the grid takes or lets go of liquid, a few at a time
	for (int i = 0; i < PER_FRAME && !m_relit.empty(); i++) {
		m_rebuild.insert(*m_relit.begin());
		m_relit.erase(m_relit.begin());
	}
	m_rebuild.insert(m_unowned.begin(), m_unowned.end());
	m_unowned.clear();
	m_rebuild.insert(m_reflat.begin(), m_reflat.end());
	m_reflat.clear();
	return relight;
}

void Flat::letGo(const std::vector<v3s16> &blocks)
{
	m_unowned.insert(blocks.begin(), blocks.end());
}

void Flat::taken(const std::vector<v3s16> &blocks)
{
	m_reflat.insert(blocks.begin(), blocks.end());
}

size_t Flat::rebuild(ClientMap &map, u32 daynight, bool hurrying)
{
	// the last frame's still building: these wait with it
	if (!m_runner.idle()) {
		m_reflat.insert(m_rebuild.begin(), m_rebuild.end());
		trace::count("Water: flat frames behind [#]", 1, trace::Fold::Sum);
		return m_rebuild.size();
	}
	m_runner.wait(); // (idle: rethrows what it threw)
	{
		TF_ZONE("Water: flat, adopted");
		adopt();
	}
	static const std::string BUILDING = "water built";
	frame::Slice slice = m_budget.slice(BUILDING, hurrying ? HURRIED_US : BUDGET_US);
	for (v3s16 bp : m_rebuild) {
		if (!slice.more()) {
			m_reflat.insert(bp);
			continue;
		}
		auto it = m_blocks.find(bp);
		if (it == m_blocks.end())
			continue;
		TF_ZONE("Water: flat snapshot");
		m_jobs.push_back(Job{ bp, it->second.nodes,
				std::make_unique<Snapshot>(Snapshot::Opts{ /*map*/ map, /*grid*/ m_grid, /*held*/ m_held,
						/*blockpos*/ bp, /*nodes*/ it->second.nodes }),
				daynight });
	}
	trace::count("Water: flat blocks built [#]", m_jobs.size(), trace::Fold::Sum);
	trace::count("Water: flat blocks waiting [#]", m_reflat.size(), trace::Fold::Last);
	m_taking = std::move(m_takes);
	m_takes.clear();
	if (!m_jobs.empty() || !m_taking.empty())
		m_runner.start([this] {
			for (Take &t : m_taking) {
				TF_ZONE("Water flat: take");
				t.taken = take::of(m_ndef, *t.region, t.blockpos, t.was, t.ground);
				t.region->shed(); // (only its blocks left for the main thread)
			}
			TF_ZONE("Water flat: build");
			s64 slowest = 0;
			for (Job &job : m_jobs) {
				const s64 began = micros();
				scene::SMeshBuffer *mesh = nullptr;
				quads::emptied(mesh);
				m_faces.build({ /*blockpos*/ job.blockpos, /*nodes*/ job.nodes, /*mesh*/ mesh, /*daynight*/ job.daynight },
						*job.snapshot);
				mesh->recalculateBoundingBox();
				job.mesh = mesh;
				job.snapshot->shed();
				slowest = std::max(slowest, micros() - began);
			}
			trace::count("Water: flat slowest block [us]", slowest, trace::Fold::Max);
		});
	return m_rebuild.size();
}

// What the thread built, in its blocks' place (those still here); and what it took, shown (drawn again next frame)
void Flat::adopt()
{
	for (Take &t : m_taking) {
		Block &b = m_blocks[t.blockpos];
		b.nodes = std::move(t.taken.nodes);
		b.gliding = b.gliding || t.taken.gliding;
		m_reflat.insert(t.blockpos);
		// a neighbour's sides face this one's liquid
		for (v3s16 d : SIDES)
			if (m_blocks.count(t.blockpos + d))
				m_reflat.insert(t.blockpos + d);
		forgetIfDry(t.blockpos);
	}
	{
		TF_ZONE("Water: flat, regions let go");
		m_taking.clear(); // (their blocks let go of here, on the main thread)
	}
	for (Job &job : m_jobs) {
		auto it = m_blocks.find(job.blockpos);
		if (it == m_blocks.end() || !job.mesh)
			continue;
		if (it->second.mesh)
			it->second.mesh->drop();
		it->second.mesh = std::exchange(job.mesh, nullptr);
		it->second.mesh->setDirty();
	}
	TF_ZONE("Water: flat, snapshots let go");
	dropJobs();
}

void Flat::dropJobs()
{
	for (Job &job : m_jobs)
		if (job.mesh)
			job.mesh->drop();
	m_jobs.clear();
}

void Flat::render(video::IVideoDriver *driver, v3s16 offset)
{
	for (const auto &[bp, b] : m_blocks) {
		if (!b.mesh || b.mesh->getIndexCount() == 0)
			continue;
		// as ClientMap culls its blocks: by the block's middle and reach
		const v3f middle = intToFloat(bp * MAP_BLOCKSIZE, 1) + v3f(MAP_BLOCKSIZE * 0.5f - 0.5f);
		if (middle.getDistanceFrom(m_camera) > m_range + BLOCK_REACH)
			continue;
		core::matrix4 world;
		world.setTranslation(intToFloat(bp * MAP_BLOCKSIZE - offset, BS));
		driver->setTransform(video::ETS_WORLD, world);
		driver->drawMeshBuffer(b.mesh);
	}
}

// A block with no water shown is no block of ours: every block that arrives is taken (its ground's new), and kept,
// each frame's walk over them (gliding, rivers, drawing) was a fifth of the main thread
void Flat::forgetIfDry(v3s16 blockpos)
{
	auto it = m_blocks.find(blockpos);
	if (it == m_blocks.end() || !it->second.nodes.empty())
		return;
	if (it->second.mesh)
		it->second.mesh->drop();
	m_relit.erase(blockpos);
	m_reflat.erase(blockpos);
	m_blocks.erase(it);
}

} // namespace liquids
