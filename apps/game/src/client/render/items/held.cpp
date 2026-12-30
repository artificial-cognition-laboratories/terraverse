// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/items/held.h"
#include "library/platform/base/irr_v2d.h"
#include "src/client/render/items/fitting.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/build/define/items/moving.h"
#include "src/engine/build/define/items/part.h"
#include <CMeshBuffer.h>
#include <SMesh.h>
#include <array>

namespace held {

namespace {
scene::SMeshBuffer *add(scene::SMesh *mesh, video::ITexture *white);
// each corner where `at` puts it, each normal as `way` turns it
template <class At, class Way>
scene::SMesh *built(const voxels::Voxels &v, video::ITexture *white, At at, Way way, const std::array<u16, 6> &wound);
}

scene::SMesh *mesh(const voxels::Voxels &v, video::ITexture *white)
{
	const auto &s = v.size();
	const v3f middle(s[0] / 2.f, s[1] / 2.f, s[2] / 2.f);
	// a metre a unit (as an extruded 16-pixel icon spans one), at however fine its cells are
	return built(v, white, [&](v3f c) { return (c - middle) / v.perMetre(); }, [](v3f n) { return n; }, { 0, 1, 2, 0, 2, 3 });
}

scene::SMesh *part(const voxels::Voxels &v, video::ITexture *white)
{
	// (two axes changing places turns a face inside out: wound the other way)
	return built(v, white, [](v3f c) { return (parts::turned(c) / 16 - v3f(0.5f)) * BS; }, parts::turned, { 0, 2, 1, 0, 3, 2 });
}

scene::SMesh *worn(const ::worn::Piece &piece, int side, video::ITexture *white)
{
	const Fitting fit(piece, side);
	return built(piece.voxels, white, [&](v3f c) { return fit.at(c) * BS; }, [&](v3f n) { return fit.way(n); }, fit.wound());
}

scene::SMesh *moving(const ::moving::Piece &piece, video::ITexture *white)
{
	const auto over = [](v3f p) { return v3f(p.X, p.Y, -p.Z); };
	const v3f from = piece.at - piece.about;
	const float scale = BS / piece.voxels.perMetre();
	return built(piece.voxels, white, [&](v3f c) { return over(c + from) * scale; }, over, { 0, 2, 1, 0, 3, 2 });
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

template <class At, class Way>
scene::SMesh *built(const voxels::Voxels &v, video::ITexture *white, At at, Way way, const std::array<u16, 6> &wound)
{
	auto *mesh = new scene::SMesh();
	scene::SMeshBuffer *buf = nullptr;
	for (const voxels::Face &f : voxels::faces(v)) {
		// a buffer's indices are 16 bits: a big thing takes more than one
		if (!buf || buf->Vertices->Data.size() + 4 > 0xFFFF)
			buf = add(mesh, white);
		const video::SColor colour(0xFF000000 | f.colour);
		const u16 base = buf->Vertices->Data.size();
		for (const v3f &c : f.corners)
			buf->Vertices->Data.emplace_back(at(c), way(f.normal), colour, v2f(0, 0));
		for (u16 k : wound)
			buf->Indices->Data.push_back(base + k);
	}
	for (u32 i = 0; i < mesh->getMeshBufferCount(); i++)
		mesh->getMeshBuffer(i)->recalculateBoundingBox();
	mesh->recalculateBoundingBox();
	return mesh;
}
} // namespace

} // namespace held
