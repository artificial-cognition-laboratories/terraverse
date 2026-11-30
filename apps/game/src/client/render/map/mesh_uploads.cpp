// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/map/mesh_uploads.h"
#include "src/client/render/map/mesh/mapblock_mesh.h"
#include "src/client/world/frame/budget.h"
#include "library/trace/trace.h"

namespace {
const std::string SENDING = "upload meshes";
constexpr u64 SEND_MOST_US = 8000; // (one mesh ~0.13 ms. No floor (sprint 138): the frame's slack is its share, and its first always goes)
} // namespace

MeshUploads::~MeshUploads()
{
	for (MeshUpdateResult &r : m_queue)
		r.dropBlocks(); // (the blocks they hold: let go of on the main thread, as the client would have)
}

void MeshUploads::step(MeshUpdateManager &made, video::IVideoDriver *driver, frame::Budget &budget)
{
	MeshUpdateResult r;
	while (made.getNextResult(r)) {
		m_queue.push_back(std::move(r));
		r = MeshUpdateResult();
	}
	if (m_ready == m_queue.size())
		return;
	TF_ZONE("Client: upload mesh");
	frame::Slice slice = budget.slice(SENDING, SEND_MOST_US);
	const auto more = [&] { return slice.more(); };
	for (; m_ready < m_queue.size(); m_ready++) {
		MapBlockMesh *mesh = m_queue[m_ready].mesh.get();
		if (mesh && !mesh->isEmpty() && !mesh->upload(driver, more))
			break;
	}
	slice.left(m_queue.size() - m_ready);
	trace::count("Client: meshes to upload [#]", m_queue.size() - m_ready, trace::Fold::Last);
}

std::optional<MeshUpdateResult> MeshUploads::next()
{
	if (m_ready == 0)
		return std::nullopt;
	std::optional<MeshUpdateResult> r(std::move(m_queue.front()));
	m_queue.pop_front();
	m_ready--;
	return r;
}
