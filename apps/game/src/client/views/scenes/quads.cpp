// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/scenes/quads.h"
#include <IVideoDriver.h>
#include <SMaterial.h>

namespace shell {

namespace {

const size_t MOST = 60000; // vertices to a batch: its indices are 16-bit

float lightOf(v3f n);

} // namespace

void Quads::set(std::optional<Mesh> mesh)
{
	if (mesh && m_version == mesh->version)
		return;
	m_batches.clear();
	m_version.reset();
	if (!mesh)
		return;
	m_version = mesh->version;
	for (const Quad &q : mesh->quads) {
		if (m_batches.empty() || m_batches.back().vertices.size() + 4 > MOST)
			m_batches.emplace_back();
		Batch &b = m_batches.back();
		const float l = lightOf(q.normal);
		const u16 first = (u16)b.vertices.size();
		for (int k = 0; k < 4; k++) {
			const video::SColor &o = q.colour[k];
			const video::SColor c(o.getAlpha(), (u32)(o.getRed() * l), (u32)(o.getGreen() * l), (u32)(o.getBlue() * l));
			b.vertices.emplace_back(q.corner[k], q.normal, c, v2f(0, 0));
		}
		// (wound as the game draws a plant's: views/game/plants/catalogue.cpp)
		for (const u16 k : { 0, 1, 2, 2, 3, 0 })
			b.indices.push_back(first + k);
	}
}

void Quads::draw(video::IVideoDriver *driver)
{
	video::SMaterial mat;
	mat.MaterialType = video::EMT_SOLID;
	mat.FogEnable = false;
	mat.ColorMask = video::ECP_RGB;
	driver->setMaterial(mat);
	for (const Batch &b : m_batches)
		driver->drawVertexPrimitiveList(b.vertices.data(), (u32)b.vertices.size(), b.indices.data(), (u32)b.indices.size() / 3,
				video::EVT_STANDARD, scene::EPT_TRIANGLES, video::EIT_16BIT);
}

namespace {

// The scene's faces' light (Scene's FACES) for an axis's way, blended by how far the quad faces each.
float lightOf(v3f n)
{
	return n.X * n.X * (n.X > 0 ? 0.72f : 0.86f) + n.Y * n.Y * (n.Y > 0 ? 1.f : 0.45f) + n.Z * n.Z * (n.Z > 0 ? 0.6f : 0.8f);
}

} // namespace

} // namespace shell
