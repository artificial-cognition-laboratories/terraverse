// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/render/shaders/shader.h"
#include "library/platform/base/irrlichttypes_bloated.h"
#include <SColor.h>
#include <array>

/*
	The light outdoors this frame, as every world shader takes it (registry/shaders/include/lighting.glsl):
	the brighter star and the sky, from the body's own air (planetarium::Sky works it out). Sprint 159.
*/
struct Daylight
{
	v3f way{ 0, 1, 0 };            // toward the brighter star (scene axes), unit
	video::SColorf sun{ 0, 0, 0 }; // its light after the air: its colour, brightest channel 1 in full day; 0 once down
	video::SColorf sky{ 0, 0, 0 }; // the sky's on a surface facing up (its upper half, cosine-weighted, as drawn)
	// the sky as drawn at a few ways, for what mirrors it (air::SkyImage::dome: 3°, 25° and straight up, each toward
	// the star, side on and away); black with no air
	std::array<video::SColorf, 9> dome{};
};

// Hands the daylight to every shader as it's drawn. It holds this frame's: until it's first set (a world's first
// frames, before its sky's worked out), none, and the world's lit only by its lamps and the night's floor.
class DaylightUniforms : public IShaderUniformSetterFactory
{
public:
	void set(const Daylight &daylight) { m_daylight = daylight; }
	// The ground's colour about the eye, as it sends light back up (linear albedo; sprint 161, GroundBounce): a grey
	// meadow's until it's first set
	void ground(video::SColorf albedo) { m_ground = albedo; }
	IShaderUniformSetter *create(const std::string &name) override;

private:
	Daylight m_daylight;
	video::SColorf m_ground{ 0.3f, 0.3f, 0.3f };
};
