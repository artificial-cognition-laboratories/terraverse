// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/map/detail/remaking.h"
#include "src/client/render/map/mesh_generator_thread.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/client/render/map/mesh/mapblock_mesh.h"
#include "library/platform/trace/trace.h"
#include <algorithm>
#include <chrono>

namespace detail {

// made again a little a frame (not urgent, alone: their neighbours' detail is their own): asking for one reads the
// blocks round it, so it's time that's counted, not meshes
static constexpr std::chrono::microseconds EACH_FRAME(1000);

void Remaking::follow(v3s16 camera, Sight sight, MeshUpdateManager &meshes, Map &map)
{
	const auto start = std::chrono::steady_clock::now();
	if (camera != m_camera) {
		m_camera = camera;
		meshes.setCamera(camera); // (each node: the meshes queued are made nearest it)
	}
	const v3s16 moved = camera - m_weighed;
	const bool far = std::max({ std::abs(moved.X), std::abs(moved.Y), std::abs(moved.Z) }) >= WEIGH_EVERY;
	if (far || !m_sight || sight != *m_sight) {
		// weighed again from the start: what was being weighed is for where the camera was
		m_weighed = camera;
		m_sight = sight;
		meshes.see(sight);
		m_weighing.clear();
		m_weighing.reserve(m_made.size());
		for (const auto &[p, detail] : m_made)
			m_weighing.push_back(p);
		m_weighed_upto = 0;
		m_wanting.clear();
	}
	if (!m_weighing.empty()) {
		TF_ZONE("Mesh detail: weigh");
		if (weigh(meshes, map, start)) {
			// all weighed: the wanting made again, nearest first (taken from the back)
			const v3s16 at = getNodeBlockPos(m_weighed);
			std::sort(m_wanting.begin(), m_wanting.end(), [&](v3s16 a, v3s16 b) {
				return (a - at).getLengthSQ() > (b - at).getLengthSQ();
			});
			m_pending = std::move(m_wanting);
			m_wanting.clear();
			m_weighing.clear();
		}
	}
	TF_ZONE("Mesh detail: ask");
	while (!m_pending.empty() && std::chrono::steady_clock::now() - start < EACH_FRAME) {
		const v3s16 p = m_pending.back();
		m_pending.pop_back();
		auto it = m_made.find(p);
		if (it == m_made.end() || !map.getBlockNoCreateNoEx(p))
			continue;
		it->second = meshes.detailAt(p); // asked: not again till it changes again
		meshes.updateBlock(&map, p, false, false);
	}
}

// The meshes whose ring the camera crossed, a few hundred at a time between looks at the clock.
bool Remaking::weigh(MeshUpdateManager &meshes, Map &map, std::chrono::steady_clock::time_point start)
{
	for (; m_weighed_upto < m_weighing.size(); m_weighed_upto++) {
		if ((m_weighed_upto & 255) == 255 && std::chrono::steady_clock::now() - start >= EACH_FRAME)
			return false;
		const v3s16 p = m_weighing[m_weighed_upto];
		const auto it = m_made.find(p);
		if (it == m_made.end())
			continue; // (let go of since)
		const MapBlock *block = map.getBlockNoCreateNoEx(p);
		if (!block) {
			meshes.forgetDetail(p);
			m_made.erase(it);
			continue;
		}
		if (meshes.detailAt(p) == it->second)
			continue;
		// (one the same at every detail, its ground drawn from heights that hold every level, isn't made again for it:
		// sprint 135)
		if (block->mesh && block->mesh->detailFree()) {
			it->second = meshes.detailAt(p);
			continue;
		}
		m_wanting.push_back(p);
	}
	return true;
}

} // namespace detail
