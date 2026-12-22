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
	std::optional<std::string> tracer_effect = std::nullopt; // its shot in flight (sprint 191), flown to where it lands
	std::optional<std::string> sound = std::nullopt; // the media it plays firing, heard from the muzzle; none: silent
	std::optional<std::string> reload_sound = std::nullopt; // the media it plays as it's loaded, from the player; none: silent
};

// A grenade: thrown, it goes off after its fuse, its casing flying as fragments.
struct Grenade
{
	float fuse;     // s
	double joules;
	float thrown;   // m/s
	u16 fragments;
	Shot fragment;
	std::optional<std::string> sound = std::nullopt; // the media its blast plays; none: silent
};

// A spout (sprint 189): pours a stream of one substance, `rate` drops a second while it's held, each `litres` of it at
// `kelvin`, thrown at `speed`; whatever it lands on gets it, as the world's matter: water douses, lava burns. Filled
// from its tank's worth of that liquid close by (anywhere, in creative).
struct Spout
{
	std::string matter; // a substance ("water"), or a rock poured as its minerals ("basalt": lava)
	float kelvin;
	float rate;   // drops a second
	float litres; // each drop
	float speed;  // m/s it leaves at
	float spread; // degrees each strays at most
	float tank;   // litres it holds
	std::optional<std::string> effect = std::nullopt; // each drop's, from the muzzle (content.effects)
};

// A detonator: sets off the charges its holder placed within its range.
struct Detonator
{
	float range; // m
};

} // namespace arms
