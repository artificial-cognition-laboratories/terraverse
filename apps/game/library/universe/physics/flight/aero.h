// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_aabb3d.h"
#include "library/platform/base/irr_v3d.h"
#include <vector>

/*
	What air does to a shape (sprint 103). Nothing is a wing by name: a body's
	boxes are sliced along each way across its front, and what's long and thin
	in a slice is a wing's section there. Where it slopes, how it's curved and
	how thick it is are read off the section; slices side by side make a wing,
	and how far it spans against its chord is how little it wastes. A fin is
	the same on its side.

	Everything also pushes back with the area it shows along each of its own
	axes, so a plate flat on is a parachute. Thin sections are taken out of the
	area shown ahead: they part the air, and pay in friction instead.
*/
namespace physics {

struct Surface
{
	v3f at;      // where it pushes: its quarter chord (nodes, the body's frame)
	v3f normal;  // unit: its positive side
	v3f chord;   // unit: toward its front
	float area;  // m²
	float incidence; // radians: its front above its back, toward `normal`
	float camber;    // of its chord: its middle above the line front to back
	float thickness; // of its chord
	float aspect;    // its wing's span² / area
	float span = 0;  // m: how much of its wing it is, across the air (its chord's its area over it)
	// unit: the line its wing's quarter chords lie along at this end, in its plane (sprint 144): across
	// the air for a straight wing, back toward the tip for a swept one. None: straight.
	v3f line{ 0, 0, 0 };
};

struct Aero
{
	std::vector<Surface> surfaces;
	v3f shown;      // m²: its silhouette along x, y and z
	v3f centre[3];  // the middle of each silhouette (nodes, the body's frame)
	// m²: what it drags like going along each axis, + then − (sprint 143): its
	// silhouette, each bit of it as square on to the air as its surface is
	// there, and a little for the wake behind. A face flat on is its area, a
	// long taper a tenth of it.
	float drags[3][2] = {};
};

// Each body's (sprint 143): its boxes, all in one frame. Wings are found
// across them all, so a hinged aileron is of its wing, and a wing's aspect
// is tip to tip across what it passes through (a fuselage), a tail's its own.
// `ahead` a unit vector, taken as its nearest axis.
std::vector<Aero> aeroOf(const std::vector<std::vector<aabb3f>> &bodies, v3f ahead);
// One body's alone.
Aero aeroOf(const std::vector<aabb3f> &boxes, v3f ahead);

// A surface's coefficients with the air `alpha` radians onto it, its positive
// side lifted by a positive one. Lift is along that side, drag against the flow.
// `sweep`: what its sweep leaves of how much it answers its angle (sweepOf; 1 straight).
// `mach`: its pace over the speed of sound: near it, the air's shocks cost it (sprint 144).
struct Coefficients
{
	float lift, drag;
};
Coefficients coefficients(const Surface &s, float alpha, float sweep = 1, float mach = 0);

// TEMP(2026-12-03): sea level's speed of sound (m/s) everywhere: the air's temperature isn't in
// the field yet (Here has its density only), so a thin cold sky's slower sound isn't felt.
constexpr float SOUND = 340;
// What a blunt body's drag is times, at `mach` (sprint 144): itself till 0.6, then climbing to
// about four times by the speed of sound, as the shocks off its shoulders grow.
float bluntRise(float mach);

// What a surface's sweep leaves of its lift's slope with the air `flow` coming at it (a velocity
// in its body's frame), sprint 144: DATCOM's slope with the air crossing its quarter chords' line
// as it does, over the same crossing a straight wing's. 1 for a straight wing in any slip (its lift
// already counts only the air across its chord); less for a swept one, and less on the wing
// further from the wind in a slip than the nearer: which rolls it away from the slip.
float sweepOf(const Surface &s, v3f flow);

bool centreOfLift(const std::vector<Aero> &bodies, v3f up, v3f &centre);

} // namespace physics
