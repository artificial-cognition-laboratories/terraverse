// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/tiles/tiles.h"
#include "src/client/views/planetarium/camera.h"
#include "src/client/views/planetarium/globe/lit.h"
#include "irr_ptr.h"
#include <vector>

class IShaderSource;
namespace video { class IVideoDriver; class ITexture; class IRenderTarget; }

namespace planetarium {

/*
	The shadows the land casts in the lab's sun (bench/look.h): the land drawn into a map from the sun, square over
	the ground the camera looks at, each texel its depth from the sun; the land's own shader (Lit::Bench) reads it
	back, lit where nothing nearer the sun stands. Drawn each frame, into a target of its own, put back to whatever
	was being drawn into (the window, or a picture drawn off screen).
*/
class Shadows
{
public:
	struct Opts
	{
		video::IVideoDriver *driver;
		IShaderSource *shaders;
	};
	explicit Shadows(Opts opts);
	~Shadows(); // (its map and target are the driver's: given back)
	Shadows(const Shadows &) = delete;
	Shadows &operator=(const Shadows &) = delete;

	// What it's drawn for: the tiles as the land draws them, in the body's frame less `eye` (scene units: × BS)
	struct Pass
	{
		const std::vector<far::Tiles::Drawn> &tiles;
		OrbitCamera::Vec eye;    // the camera, from the body's centre (blocks)
		OrbitCamera::Vec target; // the ground it looks at, the map's middle (blocks)
		OrbitCamera::Vec sun;    // unit: the way to the sun
		double reach;            // blocks from the middle to the map's side
		float lift;              // as Lit::Bench::lift
	};
	// The map drawn, and what the land's shader reads it by (Lit::Bench's shadows, toShadows and bias)
	struct Map
	{
		video::ITexture *texture;
		core::matrix4 toShadows;
		float bias;
	};
	Map draw(const Pass &pass);

private:
	struct Uniforms;
	Opts m_opts;
	irr_ptr<Uniforms> m_uniforms;
	video::SMaterial m_material;
	video::ITexture *m_map = nullptr, *m_depth = nullptr;
	video::IRenderTarget *m_target = nullptr;
};

} // namespace planetarium
