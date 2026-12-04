// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/base/irrlichttypes_bloated.h"
#include <optional>

class Client;

namespace headless {

/*
	How a body keeps up (sprint 145, phase 0: `pass`): each second, a line to the log of how long
	its steps took (its world, and drawing when it sees) and whether the map block it's in, and the
	one it'll be in a second on, had come from the server and been meshed. Carried over the land at
	speed by the pass probe, it says which of the client's stages is late. On only when asked
	(`--pace`): `PACE` lines a script reads.
*/
class Pace
{
public:
	struct Opts
	{
		Client &client;
	};
	explicit Pace(Opts o);

	// A step done, taking `ms` of the body's time, at `now` (ms, the body's clock).
	void step(double ms, unsigned long long now);

private:
	// What's known of a block: not come, come but not meshed, meshed.
	enum class Known { Missing, Come, Meshed };
	Known known(v3s16 block) const;
	void say(unsigned long long now);

	Opts o;
	unsigned long long m_since = 0; // the second being counted began, ms
	std::optional<v3f> m_was;       // where the player was last step, nodes
	v3f m_velocity;                 // nodes/s
	int m_steps = 0;
	double m_total = 0, m_worst = 0; // ms
	int m_over = 0;                  // steps over a frame's budget (16.7 ms)
	int m_here[3] = { 0, 0, 0 }, m_ahead[3] = { 0, 0, 0 }; // steps by Known, its own block and a second on
};

} // namespace headless
