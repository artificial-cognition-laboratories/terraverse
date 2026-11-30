// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/map/mesh/near_held.h"
#include "src/client/render/map/mesh/near_buffer.h"
#include <IMesh.h>
#include <IMeshBuffer.h>

std::shared_ptr<const NearHeld> NearHeld::of(video::IVideoDriver *driver, const scene::IMesh &mesh, Coords coords)
{
	if (!driver->queryFeature(video::EVDF_NEAR_ARENA))
		return nullptr;
	const std::optional<Packed> packed = pack(mesh, coords);
	return packed ? put(driver, mesh, *packed) : nullptr;
}

std::optional<NearHeld::Packed> NearHeld::pack(const scene::IMesh &mesh, Coords coords)
{
	Packed out;
	for (u32 b = 0; b < mesh.getMeshBufferCount(); b++) {
		const scene::IMeshBuffer *buf = mesh.getMeshBuffer(b);
		if (buf->getVertexType() != video::EVT_STANDARD || buf->getIndexType() != video::EIT_16BIT ||
				buf->getPrimitiveType() != scene::EPT_TRIANGLES)
			return std::nullopt;
		const auto *v = static_cast<const video::S3DVertex *>(buf->getVertices());
		std::vector<video::S3DVertexNear> vertices;
		vertices.reserve(buf->getVertexCount());
		for (u32 i = 0; i < buf->getVertexCount(); i++) {
			video::S3DVertex x = v[i];
			if (coords == Coords::Dropped)
				x.TCoords = v2f(0, 0);
			if (!nearpack::exact(x))
				return std::nullopt;
			vertices.push_back(nearpack::packed(x));
		}
		out.buffers.push_back(std::move(vertices));
	}
	return out;
}

std::shared_ptr<const NearHeld> NearHeld::put(video::IVideoDriver *driver, const scene::IMesh &mesh, const Packed &packed)
{
	if (!driver->queryFeature(video::EVDF_NEAR_ARENA))
		return nullptr;
	std::shared_ptr<NearHeld> held(new NearHeld(driver));
	for (u32 b = 0; b < mesh.getMeshBufferCount(); b++) {
		const scene::IMeshBuffer *buf = mesh.getMeshBuffer(b);
		held->m_ranges.push_back(driver->putNear(packed.buffers[b].data(), (u32)packed.buffers[b].size(),
				buf->getIndices(), buf->getIndexCount()));
	}
	return held;
}

NearHeld::~NearHeld()
{
	for (const auto &r : m_ranges)
		m_driver->freeNear(r);
}
