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
	float speed = 0;    // m/s as it leaves
	float mass = 0;     // kg
	float diameter = 0; // m
};

// What goes off when a grenade's fuse is out, or where a rocket lands: a blast, a casing flying apart, fire, smoke.
struct Burst
{
	double joules = 0;
	u16 fragments = 0;
	Shot fragment;
	float cone = 180; // degrees off the way it faces its fragments fly: 180, every way
	float fire = 0;  // m round it everything's set alight; 0: none
	std::optional<std::string> effect = std::nullopt; // played there (content.effects) in place of its plain fireball
	std::optional<std::string> sound = std::nullopt;  // its media; none: silent
};

// How a gun works (sprint 208): what the trigger does, and what's worked by hand between shots.
enum class Action : u8 { SINGLE, BOLT, LEVER, PUMP, REVOLVER, SEMI, BURST, AUTO, DRAW, Count };
// How it's loaded: whole (a magazine, a clip, a belt), or a round at a time, which firing breaks off.
enum class Loads : u8 { WHOLE, EACH };

// A gun: fires `pellets` shots a round, `rate` rounds a second at most, from a magazine loaded with `round`.
struct Gun
{
	std::string round; // the item it's loaded with
	Shot shot;
	float rate = 1;       // rounds a second
	Action action = Action::SEMI;
	u16 pellets = 1;      // shots each round fires
	float spread = 0;     // degrees each strays at most, down its sights
	u16 magazine = 1;     // rounds it holds
	float reload = 1;     // s to load it: whole, or each round
	Loads loads = Loads::WHOLE;
	u16 burst = 1;        // BURST: rounds a pull
	float mass = 1;       // kg: what its recoil pushes back against
	float zoom = 1.33f;   // times nearer, down its sights: a scope's magnification
	float spin = 0;       // s its barrels take to come up to speed before it fires
	float draw = 0;       // DRAW: s to draw it whole
	bool recoilless = false; // what drives its shot leaves behind it: a rocket's tube
	std::optional<Burst> bursts = std::nullopt; // what its shot does where it lands: a rocket's, a grenade's
	bool sticks = false;  // its shot stays where it lands, to be picked up: an arrow
	// The effects it plays (sprint 184: content.effects' names) in place of its plain flash and spark; none: those
	std::optional<std::string> muzzle_effect = std::nullopt, impact_effect = std::nullopt;
	std::optional<std::string> tracer_effect = std::nullopt; // its shot in flight (sprint 191), flown to where it lands
	std::optional<std::string> sound = std::nullopt; // the media it plays firing, heard from the muzzle; none: silent
	std::optional<std::string> reload_sound = std::nullopt; // the media it plays as it's loaded, from the player; none: silent

	// Fires while the trigger's held, not once a pull.
	bool automatic() const { return action == Action::AUTO; }
};

// How fast a gun's thrown back by a round, m/s: the round's momentum, and its powder's, over the gun's weight.
float recoil(const Gun &gun);

// A grenade: thrown, it bursts after its fuse, or on what it strikes.
struct Grenade
{
	float fuse = 0;     // s
	float thrown = 0;   // m/s
	bool strikes = false; // it bursts on the first thing it touches
	Burst burst;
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
