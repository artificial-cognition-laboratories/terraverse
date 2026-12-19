// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/render/map/retired_meshes.h"
#include "src/engine/render/map/mesh/mapblock_mesh.h"
#include "src/client/world/frame/budget.h"
#include "library/platform/trace/trace.h"

namespace {
const std::string FREEING = "free old meshes";
constexpr u64 FREE_MOST_US = 1000;
} // namespace

RetiredMeshes::RetiredMeshes() = default;
RetiredMeshes::~RetiredMeshes() = default; // (the rest freed at once)

void RetiredMeshes::add(MapBlockMesh *mesh)
{
	if (mesh)
		m_meshes.emplace_back(mesh);
}

void RetiredMeshes::step(frame::Budget &budget)
{
	if (m_meshes.empty())
		return;
	TF_ZONE("Client: free old meshes");
	frame::Slice slice = budget.slice(FREEING, FREE_MOST_US);
	while (!m_meshes.empty() && slice.more())
		m_meshes.pop_front();
	slice.left(m_meshes.size());
}
