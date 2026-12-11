// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/base/irrlichttypes_bloated.h"
#include <CMeshBuffer.h>
#include <SMaterial.h>
#include "src/client/views/game/shadows/layer.h"
#include <matrix4.h>
#include <memory>
#include "irr_ptr.h"
#include <vector>

class IShaderSource;
namespace video { class IVideoDriver; }

namespace march {

class Drawn;

/*
	The blocks' ground drawn from their heights (sprint 135): each block's box,
	its inside faces (so it's drawn with the eye inside it too), shaded by
	ground_march, which steps each pixel's ray across the block's columns to
	the first it meets and writes that depth. With the map's solid pass.
*/
class Pass
{
public:
	struct Opts
	{
		IShaderSource &shaders;
		float voxel_pixels; // the smallest a voxel's drawn (the LOD setting): each pixel's level picked by it
	};
	explicit Pass(Opts o);
	~Pass();
	Pass(const Pass &) = delete;
	Pass &operator=(const Pass &) = delete;

	// A block's ground, `world` where its mesh is drawn (its place's applied here)
	void add(const core::matrix4 &world, const Drawn &drawn);
	// What a frame draws it on
	struct Frame
	{
		float screen_h;          // pixels high
		float fov_y;             // the view's height, radians
		shadows::Maps shadows;   // the shadows' maps (ShadowRenderer's), none without them
	};
	// Draws what was added, and forgets it
	void draw(video::IVideoDriver *driver, const Frame &frame);

private:
	struct One
	{
		core::matrix4 world;
		const Drawn *drawn;
	};
	class Sight;
	Opts o;
	irr_ptr<Sight> m_sight; // (the shader's: its uniform)
	video::SMaterial m_material;
	scene::SMeshBuffer *m_box;
	std::vector<One> m_ones;
};

} // namespace march
