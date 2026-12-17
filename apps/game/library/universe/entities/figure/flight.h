// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <quaternion.h>

namespace figure {

struct Bones; // (skeleton.h, which holds one of these)

/*
	Flying (1 Dec): a body held straight, arms at its sides, legs together, laid along the way it's going as it
	goes faster: upright hovering, flat out by a cruise. A placeholder, hand-set, for a recorded flight (an
	Iron Man's) to take its place.
*/
class FlightPose
{
public:
	// What it should be now: `asked` eased toward the held pose while `flying`, facing as the view does, its
	// length along `velocity` (the figure's frame, nodes/s), its head turned to look along the view (`pitch`,
	// radians, the engine's: up is negative) as far as a neck goes.
	Bones step(float dt, const Bones &asked, bool flying, v3f velocity, float pitch);
	float share() const { return m_share; } // how much of what's drawn is this, 0..1

private:
	float m_share = 0;
	core::quaternion m_lean; // how far it's laid over, eased
};

} // namespace figure
