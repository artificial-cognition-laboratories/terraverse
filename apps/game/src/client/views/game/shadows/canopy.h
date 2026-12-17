// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <array>
#include <functional>
#include <IVideoDriver.h>
#include "library/platform/base/irrlichttypes_bloated.h"

class IShaderSource;

// The crowns round the eye seen from straight above (sprint 162): each spot's highest crown, in a map the frame's shaders
// read (canopy.glsl) to take the sky from what's under them. A crown's shade under it had taken only the sun, and the
// ground under a wood was lit by the sky as in the open. Drawn in the shadows' pass, after the sun's: the crowns are
// those the plants chose for it, drawn again.
class Canopy
{
public:
	struct Opts
	{
		video::IVideoDriver *driver;
		IShaderSource *shaders;
	};
	explicit Canopy(Opts o);
	~Canopy();
	Canopy(const Canopy &) = delete;
	Canopy &operator=(const Canopy &) = delete;

	static constexpr float LIFT = 10000.f; // added to a height, so a texel's 0 is none (canopy.glsl: CANOPY_LIFT)

	// Its map about `centre` (the scene, BS), drawn by `crowns` with the material type given (the canopy shader's
	// instanced twin), view and projection set
	void draw(v3f centre, const std::function<void(video::E_MATERIAL_TYPE)> &crowns);
	video::ITexture *map() const { return m_drawn ? m_map : nullptr; }
	// Its corner (scene x, z), a scene unit's share of its width, 1 drawn: canopy.glsl's canopyPlace
	const std::array<f32, 4> &place() const { return m_place; }

private:
	video::IVideoDriver *m_driver;
	IShaderSource *m_shaders;
	video::ITexture *m_map = nullptr;
	video::E_MATERIAL_TYPE m_type = video::EMT_INVALID;
	std::array<f32, 4> m_place{ 0, 0, 0, 0 };
	bool m_drawn = false;
};
