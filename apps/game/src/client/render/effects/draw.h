// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/render/effects/effects.h"
#include <CMeshBuffer.h>
#include <IVideoDriver.h>
#include <SMaterial.h>
#include <irr_ptr.h>
#include <vector>

class IShaderSource;

/*
	Effects' voxels drawn (sprint 183): a cube each, all of a blend in one instanced call (effects_shader).
	Solid ones are lit cubes written to depth; glowing ones are screened over what's behind them, tested against
	depth but never written to it, so they glow through each other and never need sorting. Drawn with the view
	and projection the caller set; a voxel at `origin` (m) is drawn at the scene's zero, `scale` scene units a
	metre (the game's BS, the lab's 1).

	Main thread: it's the driver's.
*/
class EffectsDraw
{
public:
	struct Opts
	{
		video::IVideoDriver *driver;
		IShaderSource *shaders;
		float scale;
	};
	// Throws std::runtime_error where the driver draws no instances
	explicit EffectsDraw(Opts o);

	void draw(const effects::Effects &fx, v3f origin);

private:
	void batch(const std::vector<effects::Voxel> &voxels, v3f origin);

	Opts m_o;
	irr_ptr<scene::SMeshBuffer> m_cube;
	video::SMaterial m_solid, m_glow;
	std::vector<video::IVideoDriver::SInstance> m_instances;
};
