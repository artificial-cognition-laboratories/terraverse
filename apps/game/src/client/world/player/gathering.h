// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

/*
	F held: everything lying round your feet picked up (2026-12-24), as F pressed takes the one item looked at. Held past
	HOLD, it asks the server to gather, then again each EVERY while it's still down, so what's still rolling in comes too.
	The server decides what's in reach (dropped::gather); nothing's predicted.
*/
class Gathering
{
public:
	static constexpr float HOLD = 0.3f;   // s, F down before it's a hold, not a press
	static constexpr float EVERY = 0.25f; // s, between asks while held

	// A frame: whether F is down, and time passing. True when it's time to ask the server to gather.
	[[nodiscard]] bool step(float dtime, bool down);

private:
	float m_down = 0;    // s, F held so far; 0 when up
	float m_asked = -1;  // m_down at the last ask, -1 none this hold
};
