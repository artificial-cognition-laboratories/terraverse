// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/game/breaking/hit.h"
#include "library/platform/base/irr_v3d.h"
#include <SColor.h>
#include <functional>
#include <random>
#include <vector>

/*
	Chips (sprint 155, .agents/planning/sprint-155-breaking.md): what a hit took, thrown. Each a sixteenth of
	what it was (two, merged, when a hit took many), in its own colour, thrown out of where it was struck and
	away from the stroke, tumbling; it bounces off the world's sixteenths, lies a moment and shrinks away.
	The client's alone, for show: the matter itself went where the server put it. Its own physics, not
	Jolt's: a chip's a point the size of a sixteenth, which is all it needs to be.
*/
namespace breaking {

class Chips
{
public:
	struct Opts
	{
		// Whether the world's solid at a sixteenth (the world's: node n's are n·16 to n·16 + 15).
		std::function<bool(v3s32)> solid;
		// A sixteenth's colour in what it was: its block, its param2, and the cell in its node.
		std::function<video::SColor(content_t, u8, v3s16)> colour;
		size_t most; // in the air and lying at once: past it, the oldest go
		u32 seed;
	};
	explicit Chips(Opts o);

	struct Chip
	{
		v3f at;          // nodes
		v3f velocity;    // nodes/s
		v3f axis;        // what it turns about
		float turn = 0;  // degrees
		float spin = 0;  // degrees/s
		float size;      // nodes a side
		video::SColor colour;
		float age = 0;   // s
		float lying = 0; // s at rest; 0 while it's moving
		float lies;      // s it lies before it goes
	};

	// What a hit took, thrown.
	void add(const Hit &hit);
	// `dt` s on: each flown, bounced, laid, and gone once it's lain long enough.
	void step(float dt);
	const std::vector<Chip> &all() const { return m_chips; }
	// How big it's drawn: 1, shrinking to 0 as it goes.
	static float shown(const Chip &c);

	static constexpr float GRAVITY = 9.81f; // nodes/s²: a node's a metre

private:
	// One chip at `at` (nodes), `size` a side, thrown from the hit.
	void throwOne(const Hit &hit, v3f at, float size, video::SColor colour);
	// One chip moved `dt`: each axis on its own, stopped where it'd go into the world.
	void fly(Chip &c, float dt);

	Opts o;
	std::vector<Chip> m_chips;
	std::mt19937 m_random;
};

} // namespace breaking
