// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/items/held.h"
#include "library/base/irr_v2d.h"
#include <CMeshBuffer.h>
#include <SMesh.h>

namespace held {

namespace {
constexpr f32 CELLS_PER_UNIT = 16.f;   // as an extruded 16-pixel icon spans one unit
scene::SMeshBuffer *add(scene::SMesh *mesh, video::ITexture *white);
}

scene::SMesh *mesh(const voxels::Voxels &v, video::ITexture *white)
{
	const auto &s = v.size();
	const v3f middle(s[0] / 2.f, s[1] / 2.f, s[2] / 2.f);
	auto *mesh = new scene::SMesh();
	scene::SMeshBuffer *buf = nullptr;
	for (const voxels::Face &f : voxels::faces(v)) {
		// a buffer's indices are 16 bits: a big thing takes more than one
		if (!buf || buf->Vertices->Data.size() + 4 > 0xFFFF)
			buf = add(mesh, white);
		const video::SColor colour(0xFF000000 | f.colour);
		const u16 base = buf->Vertices->Data.size();
		for (const v3f &c : f.corners)
			buf->Vertices->Data.emplace_back((c - middle) / CELLS_PER_UNIT, f.normal, colour, v2f(0, 0));
		// two triangles, wound as the corners are: counter-clockwise seen from outside
		for (u16 k : { 0, 1, 2, 0, 2, 3 })
			buf->Indices->Data.push_back(base + k);
	}
	for (u32 i = 0; i < mesh->getMeshBufferCount(); i++)
		mesh->getMeshBuffer(i)->recalculateBoundingBox();
	mesh->recalculateBoundingBox();
	return mesh;
}

namespace {
// a new buffer on the mesh, held by it
scene::SMeshBuffer *add(scene::SMesh *mesh, video::ITexture *white)
{
	auto *buf = new scene::SMeshBuffer();
	buf->getMaterial().setTexture(0, white);
	buf->getMaterial().BackfaceCulling = true;
	mesh->addMeshBuffer(buf);
	buf->drop();
	return buf;
}
} // namespace

} // namespace held
