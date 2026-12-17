// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

/*
	What the body is doing, as the figure's told it: the mover decides these (library/universe/entities/movement/src/walk.h holds what
	each means for moving), and the figure only shows them. Its timings are the figure's too, so a roll the mover
	makes and the roll the figure plays last as long.
*/
namespace figure {

// How a body holds itself (arc-movement, sprint 116).
enum class Stance : unsigned char { STAND, CROUCH, PRONE, SLIDE, ROLL, VAULT, MANTLE, HANG, WALL_RUN, DOWN, SIT };
constexpr const char *STANCE_NAMES[] = { "stand", "crouch", "prone", "slide", "roll", "vault", "mantle", "hang", "wall run", "down", "sit" };

constexpr float ROLL_TIME = 0.7f;    // s, landing and all
constexpr float ROLL_ABSORB = 0.14f; // s the legs take the fall before they spring it forward into the roll

// A kick thrown slower than this plants it: it stops for it. Faster, it's a flying kick, off the ground (sprint 105).
constexpr float FLYING_KICK_FROM = 4.5f; // nodes/s

} // namespace figure
