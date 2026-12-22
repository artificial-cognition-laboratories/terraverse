// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/figure/src/skeleton.h"

/*
	A gun brought up to the eye (sprint 191): from a pose, its arms put where the gun is held, and the gun laid
	along the view. Pure: the pose the movement made comes in, the same pose with its arms aimed goes out, and
	where the gun goes. The legs, hips and chest are left as they were: walking, crouching and leaning still show.

	At the hip it's held low at the waist, pointing ahead (hip fire); down the sights it's raised till its top is on the eye's
	line, in the middle. Between, by how far `sights` has gone (0..1), so raising it is a move, not a cut.
*/
namespace figure {

enum class Carry : u8 { PISTOL, LONG };

struct AimIn
{
	Carry carry = Carry::PISTOL;
	float pitch = 0;      // the view, radians, + down
	float sights = 0;     // 0 at the hip, 1 down the sights
	// The gun, in its own frame (nodes: its muzzle along +x, its top +y): where each hand goes, and how high its top
	// stands over the grip (what's brought to the eye)
	v3f grip;
	std::optional<v3f> support;
	float top = 0;
};

struct Aimed
{
	Bones bones;          // the pose, its arms holding the gun
	core::matrix4 gun;    // the gun's frame in the figure's (nodes): turn and place
};

Aimed aim(const Bones &posed, const AimIn &in);

} // namespace figure
