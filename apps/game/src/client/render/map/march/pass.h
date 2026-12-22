// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <CMeshBuffer.h>
#include <SMaterial.h>
#include "src/client/views/game/shadows/layer.h"
#include <matrix4.h>
#include <memory>
#include "irr_ptr.h"
#include "src/client/render/map/march/census.h"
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
		v3f eye;                 // the camera, where the blocks' worlds place them (the scene's, offset)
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
	// How a block's box is drawn (sprint 164): from outside, its front faces, its ground never nearer than they are
	// (ground_march's MARCH_FROM_OUTSIDE: so a pixel already nearer, a trunk or a leaf, isn't marched at all); from
	// inside (the eye in it, or the near plane through it), its inside, every pixel marched
	struct Way
	{
		irr_ptr<Sight> sight; // (its shader's uniforms)
		video::SMaterial material;
	};
	enum class From { Outside, Inside };
	enum class Count { No, Census }; // the census's variant counts its work (MARCH_CENSUS)
	static Way way(IShaderSource &shaders, From from, Count count);
	// Its census's: built the first time ground_march_census is on (bun perf:march), so a game never compiles them
	struct Counted
	{
		Census census;
		Way inside, outside;
	};
	void report(const Census::Counts &counts) const;
	// Whether the eye's inside a block's box (its own frame), or near enough its faces that the near plane cuts them
	static bool inside(const One &one, v3f eye);
	void drawOne(video::IVideoDriver *driver, Way &w, const One &one);
	Opts o;
	Way m_inside, m_outside;
	std::unique_ptr<Counted> m_counted;
	scene::SMeshBuffer *m_box;
	std::vector<One> m_ones;
};

} // namespace march
