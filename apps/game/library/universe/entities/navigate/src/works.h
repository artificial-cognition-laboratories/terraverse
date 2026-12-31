// Terraverse: a way that's made as it's gone: dug through what's in it, built where there's nothing to stand on.
#pragma once

#include "library/universe/entities/navigate/src/plan.h"

namespace navigate {

namespace works {

// What a body may do to the ground, and what it costs it.
struct May
{
	std::vector<float> digs; // by Cell::what: s to dig one; 0, or past its end: it mayn't, or can't
	int builds = 0;          // how many blocks it may put down
	float unseen = 4;        // s to dig what it hasn't seen, as a guess; 0: it digs nothing, and takes that to be clear
};

// One thing to be done, and where from.
struct Work
{
	enum class Fill : u8 {
		None,
		Beside, // under where it goes next, against the side of what it stands on: a bridge
		Under,  // where it stands, as it jumps: a pillar
		Ahead,  // where it goes next, to be got up on: a step
	};
	v3f stand;                // its feet, before
	std::vector<v3s16> clear; // dug, in order
	Fill fill = Fill::None;
	v3s16 filled{ 0, 0, 0 };
	v3s16 to;                 // the node it'll go to
};

struct Way
{
	bool arrives = false;
	std::optional<Work> first; // none: it's all walked
	float cost = 0;            // s
	int digs = 0, builds = 0;  // blocks, over all of it
	float left = 0;            // nodes from its end to the goal, when it doesn't arrive
	v3f end;                   // its feet, there
};

/*
	The cheapest way there, by all a body's moves and by what it may do to the ground. Only its first work is told: the
	ground's another once that's done, and what was unseen is seen, so the way's found again.
*/
Way way(const Window &ground, const plan::Ask &ask, const May &may);

} // namespace works

} // namespace navigate
