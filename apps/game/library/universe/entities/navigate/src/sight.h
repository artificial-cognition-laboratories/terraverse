// Terraverse: what an eye sees of the ground: rays through its view, each remembered as far as it gets.
#pragma once

#include "library/universe/entities/navigate/src/memory.h"

namespace navigate {

/*
	A few hundred rays a look, spread evenly over the view and never the same twice (a low-discrepancy sequence), so a
	still eye fills in what's before it in a second and a moving one sweeps. A ray remembers every node it goes through,
	open ones too, and stops at what can't be seen through. `there` is the ground as it is now: a node it doesn't know
	(not loaded) ends the ray unremembered.
*/
class Sight
{
public:
	using There = std::function<const Chunk *(v3s16 chunk)>; // as it is now; null: not loaded

	struct Eye
	{
		v3f at;
		float yaw = 0, pitch = 0; // radians, the engine's: 0 looks +z, + yaw turns toward −x, + pitch down
		float across = 1.75f, tall = 1.2f; // how wide and high it sees, radians
		float far = 64;           // nodes
	};
	// And all round it for a few nodes, whichever way it looks, what isn't behind something: the ground it's walking over is
	// known without staring at it.
	void look(const Eye &eye, int rays, const There &there, Memory &memory);
	// What it can touch: every node within `reach` of its feet to over its head, seen or not.
	static void feel(v3f foot, int reach, const There &there, Memory &memory);
	// Whether anything that can't be seen through is between two places. What isn't loaded is in the way.
	static bool clear(v3f from, v3f to, const There &there);

private:
	unsigned m_ray = 0;
};

} // namespace navigate
