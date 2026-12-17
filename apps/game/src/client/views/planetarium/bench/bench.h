// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/planetarium/bench/core.h"
#include "src/client/views/planetarium/bench/look.h"
#include "src/client/views/planetarium/bench/shadows.h"
#include "src/client/views/planetarium/bench/underfoot.h"
#include "src/client/views/planetarium/camera.h"
#include "src/client/views/planetarium/globe/lit.h"
#include <memory>

struct SEvent;
class IShaderSource;
namespace terragen { class World; }

namespace planetarium {

/*
	The lab's way of looking at the land (look.h; planning/sprint-180-terragen-bench.md, step 1), beside the
	Planetarium: the camera leaning in and kept over the ground (Underfoot), the other mouse button leaning and
	turning it, the land lit by a sun set by hand with its shadows (Shadows), and holes shown magenta (Core). Off, it
	does nothing: the Planetarium is the menu's and the game's.

	The main thread's alone, as the Planetarium is.
*/
class Bench
{
public:
	void look(const Look &look) { m_look = look; }
	const Look &look() const { return m_look; }
	bool on() const { return m_look.on; }

	// The other button's drag (leaning, turning) while on: whether it was taken
	bool mouse(const SEvent &event, OrbitCamera &camera);
	// Once a frame: the camera kept over the ground and leaning as asked (`world` the body's; none yet: as it was)
	void update(OrbitCamera &camera, const std::shared_ptr<const terragen::World> &world, double dt);

	// What the land's drawn in this frame (Lit::bench): off, the star's light; on, the lab's sun over the ground the
	// camera looks at, its shadows drawn first from `tiles` (the camera at `eye`, both in the body's frame)
	struct Frame
	{
		video::IVideoDriver *driver;
		IShaderSource *shaders;
		const OrbitCamera &camera;
		const OrbitCamera::Vec &eye;
		const std::vector<far::Tiles::Drawn> &tiles;
	};
	Lit::Bench light(const Frame &frame);
	// Under the land, while on and asked for: the magenta ball (Core)
	void holes(video::IVideoDriver *driver, const video::SMaterial &land, double sea, const v3f &centre);

private:
	Look m_look;
	Underfoot m_underfoot;
	Core m_core;
	std::unique_ptr<Shadows> m_shadows; // made at the first frame that casts them (a driver and shaders by then)
	bool m_leaning = false;
	s32 m_x = 0, m_y = 0; // the mouse, while leaning
};

} // namespace planetarium
