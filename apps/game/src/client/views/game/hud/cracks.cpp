// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/hud/cracks.h"
#include "src/client/render/textures/texturesource.h"
#include <IVideoDriver.h>
#include <S3DVertex.h>
#include <algorithm>

namespace hud {

namespace {
const char *const CRACK = "crack_anylength.png";
} // namespace

Cracks::Cracks(Opts o) :
	o(o),
	m_frames(1)
{
	video::ITexture *crack = o.textures->getTextureForMesh(CRACK);
	const core::dimension2d<u32> size = crack->getOriginalSize();
	m_frames = std::max<int>(1, size.Width ? size.Height / size.Width : 1);
	m_material.setTexture(0, crack);
	m_material.MaterialType = video::EMT_TRANSPARENT_ALPHA_CHANNEL;
	m_material.BackfaceCulling = false; // (its far faces are in what it's on: hidden by it)
	m_material.ZWriteEnable = video::EZW_OFF;
	m_material.TextureLayers[0].MinFilter = video::ETMINF_NEAREST_MIPMAP_NEAREST;
	m_material.TextureLayers[0].MagFilter = video::ETMAGF_NEAREST;
	m_material.PolygonOffsetSlopeScale = -1.f; // (over the faces it's on, never fighting them)
	m_material.PolygonOffsetDepthBias = -1.f;
}

void Cracks::draw(const std::vector<Crack> &cracks)
{
	if (cracks.empty())
		return;
	o.driver->setMaterial(m_material);
	o.driver->setTransform(video::ETS_WORLD, core::IdentityMatrix);
	static const u16 INDICES[] = { 0, 1, 2, 0, 2, 3 };
	const v3f n(0, 1, 0);
	const video::SColor white(255, 255, 255, 255);
	for (const Crack &c : cracks) {
		const int frame = std::clamp(c.frame, 0, m_frames - 1);
		const f32 v0 = (f32)frame / m_frames, h = 1.f / m_frames;
		video::S3DVertex v[4];
		for (int i = 0; i < 4; i++)
			v[i] = video::S3DVertex(c.corners[i], n, white, v2f(c.at[i].X, v0 + c.at[i].Y * h));
		o.driver->drawIndexedTriangleList(v, 4, INDICES, 2);
	}
}

} // namespace hud
