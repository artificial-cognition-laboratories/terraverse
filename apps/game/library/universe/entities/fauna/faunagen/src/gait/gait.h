// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/fauna/faunagen/src/gait/gaits.h"
#include "library/universe/entities/fauna/faunagen/src/rig/rig.h"
#include <array>
#include <vector>

/*
	Gaits: which feet are down when, and which a body chooses at a speed. A
	gait is a table row, not code: each foot's place in the cycle and the
	share of it the foot is down. Which gait a body uses comes from its own
	size, by Froude number (v² / g·hip): animals of every size change from
	walking to trotting near 0.5 and to galloping near 2.5, so a long-legged
	one walks at speeds a short one must run. Birds too, walking to running
	near 0.5; a small one only hops.
*/
namespace fauna {

constexpr float GRAVITY = 9.81f;

struct GaitRow
{
	const char *id;
	std::array<float, 4> offset; // each leg's place in the cycle when it lands, in its rig's legs' order
	float duty;   // of the cycle, each foot is down
	float froude; // the body changes up to this gait at this Froude number
	float bob;    // of the hip's height: how far the body rises and falls
	int beats;    // the body's rises a cycle: two at a walk or trot, one at a canter or gallop
	float rock;   // radians: how far it pitches nose to tail over a cycle
	float lift;   // of the hip's height: how high a swinging foot clears the ground
	float flex;   // of the spine's length: how far it bends, at a flex of 1
	float yaw;    // radians: how far each girdle swings toward the leg it's carrying forward, at a wave of 1
	float roll;   // radians: how far each girdle drops on the side whose foot is in the air
};

const GaitRow &gaitRow(Gait g);

namespace gait {

float froude(float speed, float hip);
float speed(float froude, float hip);
// The gait at a Froude number, of `gaits` (a rig's, slowest first), from the one the body is in: it
// changes up a little past each threshold and down a little before it, so it doesn't flicker at the edge.
Gait choose(float froude, Gait now, const std::vector<Gait> &gaits);
// A stride's length (m) at a Froude number: λ/h = 2.3 Fr^0.3 (Alexander and Jayes, 1983).
float stride(float froude, float hip);
// The fastest the rig goes (m/s), galloping.
float top(const Rig &rig);

} // namespace gait

} // namespace fauna
