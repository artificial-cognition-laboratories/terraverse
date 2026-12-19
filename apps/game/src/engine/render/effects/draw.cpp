// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/render/effects/draw.h"
#include "src/engine/render/shaders/shader.h"
#include "library/platform/trace/trace.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {

constexpr float MOST_EMISSION = 8; // what alpha's 255 carries (effects_shader)

irr_ptr<scene::SMeshBuffer> cube();
// A linear colour as the shader's sRGB, and its emission in alpha
video::SColor light(v3f rgb, float emission);

} // namespace

EffectsDraw::EffectsDraw(Opts o) : m_o(o), m_cube(cube())
{
	if (!o.driver->queryFeature(video::EVDF_INSTANCING))
		throw std::runtime_error("effects: this driver can't draw instances");
	const u32 solid = o.shaders->getShader("effects_shader", ShaderConstants{}, video::EMT_SOLID);
	m_solid.MaterialType = o.shaders->instanced(o.shaders->getShaderInfo(solid).material);
	m_solid.BackfaceCulling = true;
	m_solid.FogEnable = false;

	ShaderConstants glow;
	glow["GLOW"] = 1;
	const u32 added = o.shaders->getShader("effects_shader", glow, video::EMT_ONETEXTURE_BLEND);
	m_glow.MaterialType = o.shaders->instanced(o.shaders->getShaderInfo(added).material);
	// screened: each adds its light to what's behind, but less as that brightens, so many together glow white
	// slowly and keep their colour (added outright, a few overlapping are flat white)
	m_glow.MaterialTypeParam = video::pack_textureBlendFunc(video::EBF_ONE, video::EBF_ONE_MINUS_SRC_COLOR);
	m_glow.BlendOperation = video::EBO_ADD;
	m_glow.ZWriteEnable = video::EZW_OFF;
	m_glow.BackfaceCulling = true;
	m_glow.FogEnable = false;
}

void EffectsDraw::draw(const effects::Effects &fx, v3f origin)
{
	TF_ZONE("effects.draw");
	m_o.driver->setTransform(video::ETS_WORLD, core::IdentityMatrix);
	// solid first: the glow is tested against what they wrote
	for (const auto &[voxels, material] : { std::pair{ &fx.solid(), &m_solid }, std::pair{ &fx.glow(), &m_glow } }) {
		if (voxels->empty())
			continue;
		batch(*voxels, origin);
		m_o.driver->setInstances(m_instances.data(), (u32)m_instances.size());
		m_o.driver->setMaterial(*material);
		m_o.driver->drawInstanced(m_cube.get(), 0, (u32)m_instances.size());
	}
}

void EffectsDraw::batch(const std::vector<effects::Voxel> &voxels, v3f origin)
{
	m_instances.resize(voxels.size());
	const float k = m_o.scale;
	for (size_t i = 0; i < voxels.size(); i++) {
		const effects::Voxel &v = voxels[i];
		const float s = v.size * k;
		const v3f at = (v.at - origin) * k;
		float *m = m_instances[i].world; // columns: scaled axes, then the place
		std::fill(m, m + 16, 0.f);
		m[0] = m[5] = m[10] = s;
		m[12] = at.X;
		m[13] = at.Y;
		m[14] = at.Z;
		m[15] = 1;
		m_instances[i].light = light(v.rgb, v.emission);
	}
}

namespace {

irr_ptr<scene::SMeshBuffer> cube()
{
	irr_ptr<scene::SMeshBuffer> b = make_irr<scene::SMeshBuffer>();
	// each face's normal, and the two axes it spans (a × c is the face's inward way: wound backwards below, so
	// its triangles go round the normal as Quads' do, counter-clockwise seen from outside)
	const v3f faces[6][3] = {
		{ { 1, 0, 0 }, { 0, 0, 1 }, { 0, 1, 0 } }, { { -1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } },
		{ { 0, 1, 0 }, { 1, 0, 0 }, { 0, 0, 1 } }, { { 0, -1, 0 }, { 0, 0, 1 }, { 1, 0, 0 } },
		{ { 0, 0, 1 }, { 0, 1, 0 }, { 1, 0, 0 } }, { { 0, 0, -1 }, { 1, 0, 0 }, { 0, 1, 0 } },
	};
	for (const auto &[n, a, c] : faces) {
		const u16 first = (u16)b->Vertices->Data.size();
		for (const auto &[sa, sc] : { std::pair{ -1, -1 }, std::pair{ 1, -1 }, std::pair{ 1, 1 }, std::pair{ -1, 1 } }) {
			const v3f p = (n + a * (float)sa + c * (float)sc) * 0.5f;
			b->Vertices->Data.emplace_back(p, n, video::SColor(255, 255, 255, 255), v2f(0, 0));
		}
		for (const u16 i : { 0, 2, 1, 0, 3, 2 })
			b->Indices->Data.push_back(first + i);
	}
	b->recalculateBoundingBox();
	b->setHardwareMappingHint(scene::EHM_STATIC);
	return b;
}

video::SColor light(v3f rgb, float emission)
{
	const auto srgb = [](float c) {
		c = std::clamp(c, 0.f, 1.f);
		const float s = c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1 / 2.4f) - 0.055f;
		return (u32)std::lround(s * 255);
	};
	const u32 a = (u32)std::lround(std::clamp(emission / MOST_EMISSION, 0.f, 1.f) * 255);
	return video::SColor(a, srgb(rgb.X), srgb(rgb.Y), srgb(rgb.Z));
}

} // namespace
