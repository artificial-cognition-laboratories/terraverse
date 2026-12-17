// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/render/shaders/shader.h"
#include "library/render/effects/effects.h"
#include <array>

/*
	The light effects give the world this frame (sprint 183), as every world shader takes it
	(registry/shaders/include/effect_lights.glsl): the brightest few nearest the eye, in scene units about the camera
	offset. Set each frame by the effects' view; none until then.

	Main thread.
*/
class EffectLightUniforms : public IShaderUniformSetterFactory
{
public:
	static constexpr size_t MOST = 8; // as the shader's EFFECT_LIGHTS

	struct Frame
	{
		std::array<float, MOST * 4> place{}; // xyz, radius (0: none)
		std::array<float, MOST * 3> colour{};
	};
	// This frame's: `lights` (m, about the world's zero; brightest first), the scene's origin `origin` (m), `scale`
	// scene units a metre, the eye at `eye` (m)
	void set(const std::vector<effects::Effects::Light> &lights, v3f origin, float scale, v3f eye);
	IShaderUniformSetter *create(const std::string &name) override;

private:
	Frame m_frame;
};
