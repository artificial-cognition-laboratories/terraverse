// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/planetarium/globe/lit.h"
#include "src/client/render/shaders/shader.h"

namespace planetarium {

struct Lit::Uniforms : public IShaderUniformSetterRC
{
	Light light{};
	CachedPixelShaderSetting<float, 3> m_centre{"litCentre"}, m_sun{"litSun"}, m_second{"litSecond"};
	CachedPixelShaderSetting<float> m_share{"litShare"}, m_on{"litOn"}, m_penumbra{"litPenumbra"}, m_contour{"litContour"},
		m_textured{"litTextured"};
	CachedPixelShaderSetting<float, 4> m_occ[OCCLUDERS] = { {"litOcc0"}, {"litOcc1"}, {"litOcc2"}, {"litOcc3"} };
	float behind = 0, parts = 2;
	float cell = 1, blocks[2] = {}, plants = 0;
	CachedPixelShaderSetting<float> m_cell{"litCell"}, m_plants{"litPlants"};
	CachedPixelShaderSetting<float, 2> m_blocks{"litBlocks"};
	CachedVertexShaderSetting<float> m_behind{"litBehind"};
	CachedPixelShaderSetting<float> m_parts{"litParts"};

	void onSetUniforms(video::IMaterialRendererServices *s) override
	{
		m_centre.set(light.centre, s);
		m_sun.set(light.sun, s);
		m_second.set(light.second, s);
		m_share.set(&light.share, s);
		const float on = light.on ? 1 : 0;
		m_on.set(&on, s);
		m_penumbra.set(&light.penumbra, s);
		m_contour.set(&light.contour, s);
		const float textured = light.textured ? 1 : 0;
		m_textured.set(&textured, s);
		for (int i = 0; i < OCCLUDERS; i++)
			m_occ[i].set(light.occluders[i], s);
		m_behind.set(&behind, s);
		m_parts.set(&parts, s);
		m_cell.set(&cell, s);
		m_blocks.set(blocks, s);
		m_plants.set(&plants, s);
	}
};

Lit::Lit(IShaderSource *ssrc) : m_uniforms(make_irr<Uniforms>())
{
	const u32 shader = ssrc->getShader("planet_lit_shader", ShaderConstants{}, video::EMT_SOLID, m_uniforms.get());
	m_material.MaterialType = ssrc->getShaderInfo(shader).material;
	m_material.FogEnable = false;
	m_material.BackfaceCulling = false;
	// colour only: the mesh's vertex alpha marks its skirts (far/mesh.cpp),
	// and a window can show alpha
	m_material.ColorMask = video::ECP_RGB;
}

Lit::~Lit() = default;

void Lit::parts(int which)
{
	m_uniforms->parts = (float)which;
}

void Lit::standIns(bool on)
{
	m_uniforms->behind = on ? 1 : 0;
}

const video::SMaterial &Lit::material(const Light &light)
{
	m_uniforms->light = light;
	m_uniforms->plants = 0;
	m_material.TextureLayers[1].Texture = nullptr;
	return m_material;
}

const video::SMaterial &Lit::tile(const Tile &tile)
{
	m_uniforms->cell = tile.cell;
	m_uniforms->blocks[0] = tile.blocks.X;
	m_uniforms->blocks[1] = tile.blocks.Y;
	m_uniforms->plants = tile.plants ? 1 : 0;
	m_material.TextureLayers[1].Texture = tile.plants;
	return m_material;
}

} // namespace planetarium
