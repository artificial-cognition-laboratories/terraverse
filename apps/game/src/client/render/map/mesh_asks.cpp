// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/map/mesh_asks.h"
#include "library/platform/trace/trace.h"
#include <algorithm>
#include <vector>

void MeshAsks::ask(v3s16 p, bool ack, bool neighbor)
{
	auto [it, fresh] = m_asked.try_emplace(p, Asked{ ack, neighbor, std::chrono::steady_clock::now() });
	if (!fresh) {
		it->second.ack |= ack;
		it->second.neighbor &= neighbor;
		it->second.news = true;
	}
}

bool MeshAsks::flush(v3s16 camera, const std::function<bool(v3s16)> &ready, const std::function<void(v3s16, bool, bool)> &queue)
{
	if (m_asked.empty())
		return false;
	TF_ZONE("Mesh asks: queue");
	trace::count("Mesh asks: waiting [#]", (double)m_asked.size(), trace::Fold::Last);
	const auto start = std::chrono::steady_clock::now();
	// nearest first: in the map's own order, the block beside you waited behind hundreds far off as the map streamed in
	std::vector<std::pair<s32, v3s16>> order;
	order.reserve(m_asked.size());
	for (const auto &[p, asked] : m_asked) {
		const v3s16 d = p - camera;
		order.push_back({ (s32)d.X * d.X + (s32)d.Y * d.Y + (s32)d.Z * d.Z, p });
	}
	std::sort(order.begin(), order.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
	size_t held = 0, queued = 0;
	for (const auto &[far, p] : order) {
		const auto now = std::chrono::steady_clock::now();
		if (now - start >= o.each_frame)
			break;
		const auto it = m_asked.find(p);
		if (now - it->second.since < HOLD) {
			if (!it->second.news) {
				held++;
				continue;
			}
			it->second.news = false;
			if (!ready(p)) {
				held++;
				continue;
			}
		}
		queue(p, it->second.ack, it->second.neighbor);
		m_asked.erase(it);
		queued++;
	}
	trace::count("Mesh asks: held for neighbours [#]", (double)held, trace::Fold::Last);
	return queued > 0;
}

void MeshAsks::clear(bool acked)
{
	for (auto it = m_asked.begin(); it != m_asked.end();)
		it = acked || !it->second.ack ? m_asked.erase(it) : std::next(it);
}
