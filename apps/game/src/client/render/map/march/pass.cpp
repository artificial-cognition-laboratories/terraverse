// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/map/march/pass.h"
#include "src/client/render/map/march/drawn.h"
#include "src/client/render/gputime/gputime.h"
#include "src/client/render/shaders/shader.h"
#include "src/client/views/game/shadows/layer.h"
#include "src/client/render/map/detail/sight.h"
#include "library/trace/trace.h"
#include "src/shared/platform/settings/settings.h"
#include <CMeshBuffer.h>
#include <IVideoDriver.h>
#include <algorithm>

namespace march {

namespace {
// The box its columns stand in: the block, and a node over it (a top rising into the next block's lowest node)
scene::SMeshBuffer *boxOf()
{
	auto *box = new scene::SMeshBuffer();
	const f32 lo = -0.5f * BS, hi = (MAP_BLOCKSIZE - 0.5f) * BS, top = (MAP_BLOCKSIZE + 0.5f) * BS;
	for (int k = 0; k < 8; k++)
		box->Vertices->Data.emplace_back(v3f(k & 1 ? hi : lo, k & 2 ? top : lo, k & 4 ? hi : lo), v3f(0, 1, 0),
				video::SColor(0xFFFFFFFF), v2f(0, 0));
	// each face's two triangles (wound to face out: drawn from inside, front faces culled)
	static const u16 FACES[6][4] = { { 0, 2, 3, 1 }, { 4, 5, 7, 6 }, { 0, 1, 5, 4 }, { 2, 6, 7, 3 }, { 0, 4, 6, 2 }, { 1, 3, 7, 5 } };
	for (const auto &f : FACES)
		for (u16 i : { f[0], f[1], f[2], f[2], f[3], f[0] })
			box->Indices->Data.push_back(i);
	box->recalculateBoundingBox();
	box->setHardwareMappingHint(scene::EHM_STATIC);
	return box;
}
} // namespace

// The rule each pixel's level is picked by (detail::Sight): a voxel's edge, blocks, is this times its distance
class Pass::Sight : public IShaderUniformSetterRC
{
public:
	float ratio = 0;
	float pixel = 0;          // a pixel's size, nodes, a node away: how sharp a texture is wherever the ray met it
	float span[2] = { 0, 0 }; // the block's box: its floor and top, sixteenths (set before each block's drawn)
	float steps = 0;          // ground_steps: how much of a gentle step's side shade is kept (0–1)
	float tint = 0;           // ground_voxel_tint: each column's brightness, ± this (0–0.1)
	float debug = 0;          // ground_march_debug: each pixel tinted by its level, to tell the marched ground apart
	void onSetUniforms(video::IMaterialRendererServices *services) override
	{
		m_ratio.set(&ratio, services);
		m_pixel.set(&pixel, services);
		m_span.set(span, services);
		m_debug.set(&debug, services);
		m_steps.set(&steps, services);
		m_tint.set(&tint, services);
	}

private:
	CachedPixelShaderSetting<float> m_ratio{ "sightRatio" };
	CachedPixelShaderSetting<float> m_pixel{ "pixelSize" };
	CachedPixelShaderSetting<float, 2> m_span{ "span" };
	CachedPixelShaderSetting<float> m_debug{ "marchDebug" };
	CachedPixelShaderSetting<float> m_steps{ "stepShade" };
	CachedPixelShaderSetting<float> m_tint{ "voxelTint" };
};

Pass::Pass(Opts o) : o(o), m_sight(new Sight()), m_box(boxOf())
{
	const u32 shader = o.shaders.getShader("ground_march", ShaderConstants{}, video::EMT_SOLID, m_sight.get());
	m_material.MaterialType = o.shaders.getShaderInfo(shader).material;
	m_material.BackfaceCulling = false;
	m_material.FrontfaceCulling = true; // (its inside: the eye may be in it)
	m_material.FogEnable = true;
	m_material.forEachTexture([](auto &tex) {
		tex.MinFilter = video::ETMINF_NEAREST_MIPMAP_NEAREST;
		tex.MagFilter = video::ETMAGF_NEAREST;
	});
	// (the tiles mipmapped as the map's: the shader picks the level)
	m_material.TextureLayers[0].MinFilter = video::ETMINF_LINEAR_MIPMAP_LINEAR;
}

Pass::~Pass()
{
	m_box->drop();
}

void Pass::add(const core::matrix4 &world, const Drawn &drawn)
{
	m_ones.push_back({ world * drawn.place(), &drawn });
}

void Pass::draw(video::IVideoDriver *driver, const Frame &frame)
{
	const detail::Sight sight = detail::Sight::of(frame.screen_h, frame.fov_y, o.voxel_pixels);
	m_sight->ratio = sight.pixels / sight.scale;
	m_sight->pixel = 1 / sight.scale;
	m_sight->debug = g_settings->getBool("ground_march_debug") ? 1 : 0;
	// (read each frame: the settings' sliders show at once)
	m_sight->steps = std::clamp(g_settings->getFloat("ground_steps"), 0.f, 100.f) / 100;
	m_sight->tint = std::clamp(g_settings->getFloat("ground_voxel_tint"), 0.f, 10.f) / 100;
	trace::count("Ground march: blocks drawn [#]", (double)m_ones.size(), trace::Fold::Last);
	if (m_ones.empty())
		return;
	gpu::Zone gpu("Map: ground marched");
	// the shadow map, on its layer as the map's own materials have it (clientmap.cpp)
	shadows::layer(m_material, frame.shadows);
	for (const One &one : m_ones) {
		m_material.setTexture(0, one.drawn->tiles());
		m_material.setTexture(1, one.drawn->heights());
		m_material.setTexture(2, one.drawn->looks());
		m_material.setTexture(4, one.drawn->light()); // (3 is the shadow map's: ShadowRenderer::TEXTURE_LAYER_SHADOW)
		driver->setMaterial(m_material);
		driver->setTransform(video::ETS_WORLD, one.world);
		m_sight->span[0] = one.drawn->low();
		m_sight->span[1] = one.drawn->high();
		driver->drawMeshBuffer(m_box);
	}
	m_ones.clear();
}

} // namespace march
