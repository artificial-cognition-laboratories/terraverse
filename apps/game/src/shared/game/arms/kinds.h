// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include <optional>
#include <string>

/*
	What arms are (sprint 154), as a mod declares them on its items and blocks: the numbers the engine's
	mechanisms run on. SI units throughout: m/s, kg, m, s, J.
*/
namespace arms {

// A shot: a mass at a speed, slowed by the air on its section and pulled down. A bullet, a pellet, a fragment.
struct Shot
{
	float speed;    // m/s as it leaves
	float mass;     // kg
	float diameter; // m
};

// A gun: fires `pellets` shots a round, `rate` rounds a second at most, from a magazine loaded with `round`.
struct Gun
{
	std::string round; // the item it's loaded with
	Shot shot;
	float rate;       // rounds a second
	bool automatic;   // fires while held, not once a press
	u16 pellets;      // shots each round fires
	float spread;     // degrees each strays at most
	u16 magazine;     // rounds it holds
	float reload;     // s to load it
	// The effects it plays (sprint 184: content.effects' names) in place of its plain flash and spark; none: those
	std::optional<std::string> muzzle_effect = std::nullopt, impact_effect = std::nullopt;
};

// A grenade: thrown, it goes off after its fuse, its casing flying as fragments.
struct Grenade
{
	float fuse;     // s
	double joules;
	float thrown;   // m/s
	u16 fragments;
	Shot fragment;
};

// A detonator: sets off the charges its holder placed within its range.
struct Detonator
{
	float range; // m
};

} // namespace arms
