// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2021 Liso <anlismon@gmail.com>

#pragma once
#include <IMaterialRendererServices.h>
#include "src/client/render/shaders/shader.h"
#include "src/engine/platform/util/text/string.h"

// Used by main game rendering

class ShadowUniformSetter : public IShaderUniformSetter
{
	CachedPixelShaderSetting<f32, 16> m_shadow_view_proj{"m_ShadowViewProj"};
	CachedPixelShaderSetting<f32, 3> m_light_direction{"v_LightDirection"};
	CachedPixelShaderSetting<f32> m_texture_res{"f_textureresolution"};
	CachedPixelShaderSetting<f32> m_shadow_strength{"f_shadow_strength"};
	CachedPixelShaderSetting<f32, 3> m_shadow_tint{ "shadow_tint" };
	CachedPixelShaderSetting<f32> m_time_of_day{"f_timeofday"};
	CachedPixelShaderSetting<f32> m_shadowfar{"f_shadowfar"};
	CachedPixelShaderSetting<f32, 4> m_camera_pos{"CameraPos"};
	CachedPixelShaderSetting<s32> m_shadow_texture{"ShadowMapSampler"};
	CachedPixelShaderSetting<s32> m_canopy_texture{"canopyMap"};       // Terraverse (sprint 162)
	CachedPixelShaderSetting<f32, 4> m_canopy_place{"canopyPlace"};
	CachedVertexShaderSetting<f32>
		m_perspective_bias0_vertex{"xyPerspectiveBias0"};
	CachedPixelShaderSetting<f32>
		m_perspective_bias0_pixel{"xyPerspectiveBias0"};
	CachedVertexShaderSetting<f32>
		m_perspective_bias1_vertex{"xyPerspectiveBias1"};
	CachedPixelShaderSetting<f32>
		m_perspective_bias1_pixel{"xyPerspectiveBias1"};
	CachedVertexShaderSetting<f32>
		m_perspective_zbias_vertex{"zPerspectiveBias"};
	CachedPixelShaderSetting<f32> m_perspective_zbias_pixel{"zPerspectiveBias"};

public:
	ShadowUniformSetter() = default;
	~ShadowUniformSetter() = default;

	virtual void onSetUniforms(video::IMaterialRendererServices *services) override;
};

class ShadowUniformSetterFactory : public IShaderUniformSetterFactory
{
public:
	virtual IShaderUniformSetter *create(const std::string &name) {
		if (str_starts_with(name, "shadow/"))
			return nullptr;
		return new ShadowUniformSetter();
	}
};

// Used by depth shader

class ShadowDepthUniformSetter : public IShaderUniformSetterRC
{
public:
	virtual void onSetUniforms(video::IMaterialRendererServices *services) override;

	f32 MaxFar{2048.0f}, MapRes{1024.0f};
	f32 PerspectiveBiasXY {0.9f}, PerspectiveBiasZ {0.5f};
	v3f CameraPos;

private:
	// Terraverse (sprint 161): never cached. One setter serves several programs (a depth shader and its instanced
	// twin, ShaderSource::instanced), and GL keeps uniforms per program: cached, the twin drawn just after the
	// original was never sent the light's matrix, kept zeros, and the plants cast nothing.
	CachedVertexShaderSetting<f32, 16, false> m_light_mvp_setting{"LightMVP"};
	CachedVertexShaderSetting<f32, 1, false> m_map_resolution_setting{"MapResolution"};
	CachedVertexShaderSetting<f32, 1, false> m_max_far_setting{"MaxFar"};
	CachedPixelShaderSetting<s32, 1, false>
		m_color_map_sampler_setting{"ColorMapSampler"};
	CachedVertexShaderSetting<f32, 1, false> m_perspective_bias0{"xyPerspectiveBias0"};
	CachedVertexShaderSetting<f32, 1, false> m_perspective_bias1{"xyPerspectiveBias1"};
	CachedVertexShaderSetting<f32, 1, false> m_perspective_zbias{"zPerspectiveBias"};
	CachedVertexShaderSetting<f32, 4, false> m_cam_pos_setting{"CameraPos"};
};
