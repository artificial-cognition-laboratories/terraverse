// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/arms/src/kinds.h"

/*
	How far a gun's shots stray now (its bloom): the gun's own cone, widened by moving, by being off the ground
	and by shots just fired, narrowed by crouching or lying down. One rule for the server, which strays each shot
	by it, and the client, whose crosshair draws its edge: both read the same body, so the crosshair shows where
	shots can go. Degrees, the cone's edge (ballistics::strayed's `degrees`).
*/
namespace arms::bloom {

enum class Posture : u8 { STANDING, CROUCHED, PRONE };

// How the body holding the gun is moving.
struct Motion
{
	float along = 0;  // m/s across the ground
	float up = 0;     // m/s up or down: falling, jumping
	Posture posture = Posture::STANDING;
	bool sighted = false; // down its sights, not from the hip
};

// The cone, degrees, of `gun` held by a body in `motion`, `heat` degrees bloomed by shots just fired.
float cone(const Gun &gun, const Motion &motion, float heat);
// The heat after a shot of `gun`: its recoil blooms it.
float fired(const Gun &gun, float heat);
// The heat `dt` s on: it settles fast, as the gun's brought back on.
float cooled(float heat, float dt);

} // namespace arms::bloom
