// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <SMaterial.h>
#include <array>
#include <vector>

class ITextureSource;
namespace video { class IVideoDriver; }

/*
	Luanti's crack drawn on what's being dug where it isn't a whole block's faces (2026-12-22): a part dug (¼ or ½ a
	block, Tab), smoothed ground's cell, a cut block's shape. The map's own crack is drawn in its mesh, a whole
	node's faces only; these are boxes over what's dug, each face the crack's frame across it, so a smaller box
	cracks in a smaller pattern. Drawn each frame from what the game says is being dug, never kept.
*/
namespace hud {

class Cracks
{
public:
	struct Opts
	{
		video::IVideoDriver *driver;
		ITextureSource *textures;
	};
	explicit Cracks(Opts o);

	// A face of what's being dug: its corners in the scene (BS, the camera offset taken off) and where each is on
	// the crack (0..1 across what's dug, so the faces of what's solid in it show one crack, cut to them), and the
	// crack's frame (0 .. its frames − 1)
	struct Crack
	{
		std::array<v3f, 4> corners;
		std::array<v2f, 4> at;
		int frame;
	};
	void draw(const std::vector<Crack> &cracks);

private:
	Opts o;
	video::SMaterial m_material;
	int m_frames; // in the crack's picture, one over the next
};

} // namespace hud
