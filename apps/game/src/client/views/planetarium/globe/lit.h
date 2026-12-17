// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "irr_ptr.h"
#include "library/platform/base/irrlichttypes_bloated.h"
#include <SMaterial.h>
#include <matrix4.h>

namespace video { class ITexture; }

class IShaderSource;

/*
	A body's land lit by its star: the side toward it day, the far side night,
	by the same curve as the spheres far bodies are drawn as (SystemLayer::sphere),
	so one becoming the other doesn't jump. Each pixel's way up is from the body's
	centre, so it's the ball that's lit. The land's relief is shaded on top, by
	its tiles' slopes (far/mesh.cpp), from the star and from a fixed light in
	the north-west, as a map's hillshade, so it reads from straight above.
*/
namespace planetarium {

class Lit
{
public:
	explicit Lit(IShaderSource *ssrc);
	~Lit();

	static constexpr int OCCLUDERS = 4;
	struct Light
	{
		v3f centre;     // the body's centre, as its tiles' world transform puts it
		v3f sun;        // unit: the way to the star, in the same frame
		v3f second;     // the second star's (with share 0, not read)
		float share;    // the second's part of the light, 0..1
		bool on;        // false: every side as lit (an overlay is being read)
		// What can stand between it and the star: where (as `centre`) and how big,
		// radius 0 for none. Eclipses, worked out as spheres per pixel.
		float occluders[OCCLUDERS][4];
		float penumbra; // the star's angular radius, radians
		float contour;  // blocks between contour lines on the land; 0 for none
		bool textured = false; // its colours its texture's, not its vertices' (planetarium/globe.h)
	};
	// The lab's light (bench/look.h), not the star's: no night side, a sun set by hand, the land's heights drawn
	// taller, shadows cast. Off (the default): the star's, as above. Kept till it's set again.
	struct Bench
	{
		bool on = false;
		v3f sun{ 0, 1, 0 };  // unit: the way to the lab's sun, in the frame Light::centre is in
		float relief = 3;    // how much steeper slopes are shaded than they are
		float lift = 0;      // scene units each block over the sea is drawn higher (0: as it is)
		video::ITexture *shadows = nullptr; // the land's depth seen from the sun (bench/shadows.h); none: no shadows
		core::matrix4 toShadows;            // the frame's points to that map's (−1..1, depth −1..1)
		float bias = 0;                     // depth a point may stand behind what the map holds and be lit
		int mode = 0;      // what colours the land (Look::Colour)
		float ramp = 400;  // blocks the height colours span
		float tall = 1;    // the land drawn this many times as tall
	};
	void bench(const Bench &bench);
	// The material to draw land with, for this body. Set again per body.
	const video::SMaterial &material(const Light &light);
	// What's drawn now is stand-ins (far::Tiles::behind): their depth squeezed
	// to just short of the far plane, in order, so they show only where
	// nothing's been drawn, and still hide their own walls. Drawn after the land.
	void standIns(bool on);
	// Which of a tile's parts are drawn: 0 its land, 1 its skirts, 2 both (the default)
	void parts(int which);
	// The far tile drawn next: its cells' size (blocks), its first block (far::TileKey::painted) and its plants,
	// painted on its tops (far::paintedPlants; none: none painted, as a globe's). The material to draw it with, set
	// again.
	struct Tile
	{
		float cell;
		v2f blocks;
		video::ITexture *plants;
	};
	const video::SMaterial &tile(const Tile &tile);

private:
	struct Uniforms;
	irr_ptr<Uniforms> m_uniforms;
	video::SMaterial m_material;
};

} // namespace planetarium
