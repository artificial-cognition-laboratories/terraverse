// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/map/mesh_uploads.h"
#include "src/client/render/map/mesh/mapblock_mesh.h"
#include "src/client/render/map/retired_meshes.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/client/world/frame/budget.h"
#include "library/platform/trace/trace.h"
#include <algorithm>
#include <vector>

namespace {
const std::string SENDING = "upload meshes";
constexpr s64 PAST = 2; // blocks past the range a mesh is still sent for (the range's edge, and the camera moving on)
constexpr u64 SEND_MOST_US = 8000; // (one mesh ~0.13 ms. No floor (sprint 138): the frame's slack is its share, and its first always goes)
} // namespace

MeshUploads::MeshUploads(Opts opts) : o(opts) {}

MeshUploads::~MeshUploads()
{
	// (the blocks they hold: let go of on the main thread, as the client would have)
	for (auto &[_, r] : m_waiting)
		r.dropBlocks();
	for (MeshUpdateResult &r : m_ready)
		r.dropBlocks();
}

void MeshUploads::step(const Frame &f)
{
	MeshUpdateResult r;
	while (f.made.getNextResult(r)) {
		take(std::move(r));
		r = MeshUpdateResult();
	}
	if (m_waiting.empty())
		return;
	TF_ZONE("Client: upload mesh");
	// nearest the camera first, urgent before all (a mesh's place is its corner block: its distance from there); past
	// the range, handed on now
	const v3s16 camera = getNodeBlockPos(f.made.camera());
	const s64 reach = (s64)(f.range / MAP_BLOCKSIZE) + PAST;
	std::vector<std::pair<s64, v3s16>> order;
	order.reserve(m_waiting.size());
	for (auto it = m_waiting.begin(); it != m_waiting.end();) {
		const v3s16 d = it->first - camera;
		const s64 far = (s64)d.X * d.X + (s64)d.Y * d.Y + (s64)d.Z * d.Z;
		if (far > reach * reach && !it->second.urgent && m_sending != it->first) {
			m_ready.push_back(std::move(it->second));
			it = m_waiting.erase(it);
			continue;
		}
		order.emplace_back(m_sending == it->first ? -2 : it->second.urgent ? -1 : far, it->first);
		++it;
	}
	std::sort(order.begin(), order.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
	frame::Slice slice = f.budget.slice(SENDING, SEND_MOST_US);
	const auto more = [&] { return slice.more(); };
	for (const auto &[_, p] : order) {
		const auto it = m_waiting.find(p);
		MapBlockMesh *mesh = it->second.mesh.get();
		if (mesh && !mesh->isEmpty() && !mesh->upload(f.driver, f.ground, more)) {
			m_sending = p;
			break;
		}
		m_sending.reset();
		m_ready.push_back(std::move(it->second));
		m_waiting.erase(it);
	}
	slice.left(m_waiting.size());
	trace::count("Client: meshes to upload [#]", m_waiting.size(), trace::Fold::Last);
}

std::optional<MeshUpdateResult> MeshUploads::next()
{
	if (m_ready.empty())
		return std::nullopt;
	std::optional<MeshUpdateResult> r(std::move(m_ready.front()));
	m_ready.pop_front();
	return r;
}

void MeshUploads::take(MeshUpdateResult r)
{
	const auto it = m_waiting.find(r.p);
	if (it == m_waiting.end()) {
		const v3s16 p = r.p;
		m_waiting.emplace(p, std::move(r));
		return;
	}
	// made again before it was on the card: the newest's what's drawn; the older's acks still owed
	MeshUpdateResult &old = it->second;
	r.ack_list.insert(r.ack_list.end(), old.ack_list.begin(), old.ack_list.end());
	r.urgent |= old.urgent;
	if (m_sending == r.p)
		m_sending.reset();
	o.retired.add(old.mesh.release());
	old.dropBlocks();
	old = std::move(r);
}
