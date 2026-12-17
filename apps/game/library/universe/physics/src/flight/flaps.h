// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/physics/src/flight/aero.h"
#include "library/universe/physics/src/rigid/world.h"
#include <vector>

namespace physics {

/*
	Flaps (sprint 143): a surface hinged on the back of a wing's section is part of it, not a
	little wing of its own. Turned down, it bends the whole section's camber: the section flies as
	if its angle were τ·δ more (thin aerofoil theory: τ ≈ 0.5 for a quarter of its chord), over the
	span it covers and on their chords together. Flown alone, a deflected aileron meets the air at
	the wing's angle and its own and stalls by 20°; one on its wing doesn't.

	Paired once from an assembly's shape, as built: each by its hinge, the wing's section ahead
	of it lined up, its back edge at the flap's front. A flap's angle is read off the two bodies
	as they've turned, whatever turns it (a pilot's stick, the wind on a free one).
*/
struct Flap
{
	size_t wing_body, wing; // the section ahead: its body, and which of its surfaces
	size_t flap_body, flap;
	float share; // of the section's span it covers
	float tau;   // how much of its angle the section answers by (its share of the chord)
};

std::vector<Flap> flapsOf(const Assembly &a, const std::vector<Aero> &aero);

// What a surface flies as now: a section with its flap, or a flap flown with its section.
struct Bend
{
	float incidence = 0; // radians more, from its flap
	float area = 0;      // m² more: its flap's chord
	bool flown = true;   // false: a flap, flown as part of its section
};

// Each surface of each body as its flaps have it, from how each body's turned (the assembly's
// frame to the world's, as built: every body's the same then).
std::vector<std::vector<Bend>> bendsOf(const std::vector<Flap> &flaps, const std::vector<Aero> &aero,
		const std::vector<Quat> &turns);

} // namespace physics
