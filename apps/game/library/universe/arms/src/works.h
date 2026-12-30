// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/arms/src/kinds.h"
#include <optional>
#include <set>

/*
	A gun's works (sprint 208): where each of its moving parts is now, and which hand's on one. The mod says how far a
	part goes (its slide 4 cm back, its bolt's handle a quarter turn); this says when: a slide snaps back and home as
	it fires and stays back on an empty magazine, a bolt's turned and drawn between shots, a magazine drops out and a new one goes
	in. Pure: a gun's state in, strokes out. The figure draws them, yours and everyone's alike.
*/
namespace arms::works {

// A gun's parts, in the order they're sent (terra's MOVING). BODY is what doesn't move.
enum class Part : u8 { BODY, SLIDE, BOLT, PUMP, LEVER, HAMMER, CYLINDER, MAGAZINE, BARREL, SPINNER, STRING, ROUND, Count };

// What a gun's doing, as whoever draws it knows.
struct State
{
	static constexpr float LONG_AGO = 1e6f;
	Action action = Action::SEMI;
	Loads loads = Loads::WHOLE;
	float interval = 1;        // s between shots
	float fired = LONG_AGO;    // s since the last
	u32 shots = 0;             // fired since it was taken up: a cylinder's place
	bool loaded = true;        // a round's in it
	std::optional<float> reloading = std::nullopt; // how far through loading (whole, or this round), 0..1
	float drawn = 0;           // DRAW: how far, 0..1
	float turns = 0;           // its spun barrels' turns so far
};

// How far a part is through its travel and its turn (0 home, 1 all the way; a cylinder's and a spinner's turn go on), and
// whether it's there to be seen (a magazine being changed isn't, a moment; a rocket fired isn't).
struct Stroke
{
	float by = 0;
	float turn = 0;
	bool shown = true;
};
Stroke stroke(Part part, const State &s);

// A hand off its grip and on a part: which, and how much of the way there (0..1).
struct Hand
{
	enum class Side : u8 { RIGHT, LEFT };
	Side side;
	Part part;   // BODY: at the pouch, for a round
	float on;
};
// Whose hand's working what, of the parts this gun has.
std::optional<Hand> hand(const State &s, const std::set<Part> &has);

// How far it's brought down off the aim to be loaded, 0..1.
float lowered(const State &s);
// What's left of the last shot's shove, 1 as it fires to 0.
float shoved(const State &s);

} // namespace arms::works
