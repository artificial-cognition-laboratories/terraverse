// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <SColor.h>

class Map;
class NodeDefManager;

/*
	The ground's colour about the eye (sprint 161): what the light bounced up off it
	is tinted by, warm over sand, green over a meadow, so what stands on it is lit
	from below in its colour (lighting.glsl's groundAlbedo). Its top faces sampled
	round the eye a few times a second, their colours (each block's texture's
	average, tinted as it's drawn) averaged, and eased toward, so walking from
	sand onto grass the light turns over a second or so, never at a step.
*/
class GroundBounce
{
public:
	struct Opts
	{
		const NodeDefManager &ndef;
	};
	explicit GroundBounce(Opts o);

	// This frame's albedo (linear), the eye at `eye` (nodes)
	video::SColorf update(Map &map, v3f eye, float dtime);

private:
	Opts o;
	video::SColorf m_albedo{ 0.3f, 0.3f, 0.3f }; // as eased
	video::SColorf m_target{ 0.3f, 0.3f, 0.3f }; // as last sampled
	float m_since = 1e9f; // s since it was sampled
};
