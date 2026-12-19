// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/universe/arms/src/kinds.h"
#include <random>

/*
	A shot in flight (sprint 154): a mass slowed by the air on its section, ½ρC_dAv², and pulled down. One
	rule for a bullet, a pellet and a fragment; what tells them apart is their mass, size and speed. In
	metres, seconds and kilograms.
*/
namespace ballistics {

constexpr float DRAG = 0.4f;           // a shot's drag coefficient: between a pointed bullet's and a tumbling fragment's
constexpr float J_PER_HP = 120;        // what it takes to do a point of harm: a pistol's round about 4, a rifle's a life
constexpr float SPENT = 40;            // m/s: slower than this, it harms no one and isn't traced further
constexpr float STEP = 1 / 240.f;      // s each step of its flight

// Where it is and how it's going.
struct Flight
{
	v3f pos; // m
	v3f vel; // m/s
};

// Its flight `dt` on: in air of density `rho` (kg/m³), pulled by `gravity` (m/s², the way down and how hard).
Flight step(const Flight &f, const arms::Shot &s, float rho, v3f gravity, float dt);

// `dir` strayed at random up to `degrees`: a point in a disc across the way it's aimed, out to the cone's edge.
v3f strayed(v3f dir, float degrees, std::mt19937 &random);

// Its energy at `speed` (J).
float energy(const arms::Shot &s, float speed);

// The harm it does arriving at `speed`, in hit points.
float harm(const arms::Shot &s, float speed);

} // namespace ballistics
