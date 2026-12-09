// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/tiles/boxes.h"
#include "src/client/views/game/far/grain.h"
#include "src/shared/base/constants.h"
#include "src/shared/base/exceptions.h"
#include <IVideoDriver.h>
#include <atomic>
#include <string>

namespace far {

namespace {
video::ITexture *made(video::IVideoDriver *driver, const char *what, video::ECOLOR_FORMAT format, u32 w, u32 h, const void *data);
irr_ptr<scene::SMeshBufferLightMap> cells(s32 i0, s32 j0, s32 n);
} // namespace

std::unique_ptr<Boxes> Boxes::upload(
		video::IVideoDriver *driver, const Relief &relief, const std::vector<float> &corners, const Grain *grain)
{
	if (corners.size() != (size_t)(TILE + 1) * (TILE + 1) * 6 || relief.rim.size() != (size_t)4 * TILE)
		throw BaseException("far: a tile's boxes need its corners and its rim (Tiling::corners, Relief::rim)");
	std::vector<float> shape((size_t)SHAPE_W * SHAPE_H * 4, 0.f);
	const auto texel = [&](int x, int y) { return &shape[((size_t)y * SHAPE_W + x) * 4]; };
	for (int y = 0; y < Relief::HIGH; y++)
		for (int x = 0; x < Relief::WIDE; x++) {
			const size_t at = (size_t)y * Relief::WIDE + x;
			float *t = texel(x, y);
			t[0] = relief.heights[at];
			t[1] = (float)(relief.tops[at] & 0xffffff);
			t[2] = (float)(relief.sides[at] & 0xffffff);
			t[3] = -1.f;
		}
	if (grain)
		for (int j = 0; j < TILE; j++)
			for (int i = 0; i < TILE; i++) {
				const u32 layers = grain->of(relief.blocks[(size_t)j * TILE + i]);
				if (layers != Grain::NONE)
					shape[Relief::texel(0, i, j) * 4 + 3] = (float)layers;
			}
	for (int j = 0; j <= TILE; j++)
		for (int i = 0; i <= TILE; i++)
			for (int a = 0; a < 3; a++) {
				texel(i, CORNERS + j)[a] = corners[((size_t)j * (TILE + 1) + i) * 6 + a];
				texel(i, UPS + j)[a] = corners[((size_t)j * (TILE + 1) + i) * 6 + 3 + a];
			}
	for (int t = 0; t < TILE; t++)
		for (int side = 0; side < 4; side++)
			texel(t, RIM)[side] = relief.rim[(size_t)side * TILE + t];
	for (int j = 0; j < TILE; j++)
		for (int i = 0; i < TILE; i++)
			for (int a = 0; a < 4; a++)
				texel(i, PLANTS + j)[a] = relief.plants[((size_t)j * TILE + i) * 4 + a];
	std::unique_ptr<Boxes> b(new Boxes(driver));
	// (a skirt hangs two cells under the lowest: far_globe_shader's SKIRT)
	const float low = relief.low - 2.f * (float)relief.key.cell(), high = relief.high;
	for (size_t c = 0; c < corners.size(); c += 6)
		for (const float h : { low, high }) {
			const v3f p = v3f(corners[c] + corners[c + 3] * h, corners[c + 1] + corners[c + 4] * h, corners[c + 2] + corners[c + 5] * h) * BS;
			if (c == 0 && h == low)
				b->m_box.reset(p);
			else
				b->m_box.addInternalPoint(p);
		}
	// (read texel by texel: no mipmaps)
	const bool mipmaps = driver->getTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS);
	driver->setTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS, false);
	b->m_shape = made(driver, "shape", video::ECF_A32B32G32R32F, SHAPE_W, SHAPE_H, shape.data());
	driver->setTextureCreationFlag(video::ETCF_CREATE_MIP_MAPS, mipmaps);
	return b;
}

irr_ptr<scene::SMeshBufferLightMap> Boxes::grid()
{
	return cells(0, 0, TILE);
}

irr_ptr<scene::SMeshBufferLightMap> Boxes::block(s32 i, s32 j)
{
	return cells(i * BLOCK, j * BLOCK, BLOCK);
}

namespace {

// The boxes of n × n cells from (i0, j0) (Boxes::grid)
irr_ptr<scene::SMeshBufferLightMap> cells(s32 i0, s32 j0, s32 n)
{
	auto b = make_irr<scene::SMeshBufferLightMap>();
	auto &vertices = b->Vertices->Data;
	auto &indices = b->Indices->Data;
	const auto quad = [&](const v3f (&corner)[4], v3f normal, s32 i, s32 j, u32 alpha) {
		const u16 base = (u16)vertices.size();
		for (const v3f &c : corner)
			vertices.emplace_back(c, normal, video::SColor(alpha, 255, 255, 255), v2f((f32)i, (f32)j), v2f(0, 0));
		indices.insert(indices.end(), { base, (u16)(base + 1), (u16)(base + 2), base, (u16)(base + 2), (u16)(base + 3) });
	};
	for (s32 j = j0; j < j0 + n; j++)
		for (s32 i = i0; i < i0 + n; i++) {
			const f32 x0 = (f32)i, x1 = x0 + 1, z0 = (f32)j, z1 = z0 + 1;
			quad({ { x0, 1, z0 }, { x0, 1, z1 }, { x1, 1, z1 }, { x1, 1, z0 } }, { 0, 1, 0 }, i, j, 255);
			for (const u32 alpha : { 255u, 0u }) {
				// each side as the far mesh's (land/faces.h: Builder::side), bottom, top, top, bottom
				quad({ { x1, 0, z0 }, { x1, 1, z0 }, { x1, 1, z1 }, { x1, 0, z1 } }, { 1, 0, 0 }, i, j, alpha);
				quad({ { x0, 0, z1 }, { x0, 1, z1 }, { x0, 1, z0 }, { x0, 0, z0 } }, { -1, 0, 0 }, i, j, alpha);
				quad({ { x1, 0, z1 }, { x1, 1, z1 }, { x0, 1, z1 }, { x0, 0, z1 } }, { 0, 0, 1 }, i, j, alpha);
				quad({ { x0, 0, z0 }, { x0, 1, z0 }, { x1, 1, z0 }, { x1, 0, z0 } }, { 0, 0, -1 }, i, j, alpha);
			}
		}
	b->recalculateBoundingBox(); // (its own space, not the planet's: drawn unculled, View culls by the tile)
	b->setHardwareMappingHint(scene::EHM_STATIC);
	return b;
}

} // namespace

Boxes::~Boxes()
{
	if (m_shape)
		m_driver->removeTexture(m_shape);
}

namespace {

video::ITexture *made(video::IVideoDriver *driver, const char *what, video::ECOLOR_FORMAT format, u32 w, u32 h, const void *data)
{
	// each its own name: the driver keeps them by it
	static std::atomic<u64> next{ 0 };
	const std::string name = std::string("far boxes:") + what + ":" + std::to_string(next++);
	video::IImage *image = driver->createImageFromData(format, { w, h }, const_cast<void *>(data), false, false);
	video::ITexture *t = driver->addTexture(name, image);
	image->drop();
	if (!t)
		throw BaseException(std::string("far: could not make a tile's boxes' ") + what + " texture");
	return t;
}

} // namespace

} // namespace far
