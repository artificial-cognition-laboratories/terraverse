// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <IVideoDriver.h>
#include <SMaterial.h>
#include <functional>
#include <unordered_map>
#include <vector>

class IShaderSource;
namespace scene { class IMeshBuffer; }

/*
	A pass's block buffers kept in the driver's near arena (NearBuffer::place),
	gathered by material and drawn one call a material (IVideoDriver::drawNear),
	each placed by its block's transform as its instance: a frame's ~1 400
	opaque draws, each with its own state, become a few dozen (sprint 135). A
	material's drawn by its shader's instanced twin.
*/
class NearDraws
{
public:
	struct Opts
	{
		IShaderSource &shaders;
	};
	explicit NearDraws(Opts o);

	// The buffer gathered into its material's batch, if it's in the arena: false if it's drawn alone.
	bool add(scene::IMeshBuffer *buf, const core::matrix4 &world);
	// Each batch drawn, its material made ready by `ready` first (then turned to its twin), and all let go of.
	void draw(video::IVideoDriver *driver, const std::function<void(video::SMaterial &)> &ready);

	// A material's instanced twin (its shader's, placed by an instance's transform)
	video::E_MATERIAL_TYPE twin(video::E_MATERIAL_TYPE material);

private:
	struct Batch
	{
		video::SMaterial material;
		std::vector<video::IVideoDriver::SNearRun> runs;
		std::vector<video::IVideoDriver::SInstance> instances; // (a block's each: run i's is instance i)
	};
	IShaderSource &m_shaders;
	std::vector<Batch> m_batches; // (kept between passes, their room with them: the first m_used in use)
	size_t m_used = 0;
	std::unordered_map<int, video::E_MATERIAL_TYPE> m_twins;
};
