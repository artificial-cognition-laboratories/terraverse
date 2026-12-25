// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <vector>

/*
	How long a block broken or placed takes to be seen (2026-12-24): each edit timed from the button's press, through
	this client's prediction and the first mesh drawn with it, to the server's word on it and the mesh drawn with that.
	Counters in the debugger and the perf report, one report as each happens:

	  Build: press → predicted [ms]    the game's own wait before it acts (a dig's time, a repeat's)
	  Build: predicted → seen [ms]     the mesh: queued, made, sent to the card, taken in
	  Build: press → seen [ms]         the two: what the player feels
	  Build: press → server [ms]       the round trip, the server's step included
	  Build: server → seen [ms]        where the server's word changed what was drawn, its mesh

	and each urgent mesh's (an edit's, this client's or the server's), its wait split:

	  Mesh urgent: queued → taken [ms]  waiting for a worker
	  Mesh urgent: making [ms]          a worker making it
	  Mesh urgent: made → in [ms]       sent to the card and taken in, by the frame's budget

	The main thread's: the game, the packet handler and the mesh taken in all tell it.
*/
class EditLatency
{
public:
	// The dig or place button went down.
	void pressed();
	// This client changed its map for an edit at `node`, before the server's word.
	void predicted(v3s16 node);
	// The server's word on `node` came.
	void answered(v3s16 node);
	// A mesh taken in, as MeshUpdateResult says of it.
	struct Mesh
	{
		v3s16 corner;  // its cell's corner block
		u16 cell = 1;  // the cell's size in blocks
		u64 queued = 0, asked = 0, popped = 0, made = 0; // trace::now: asked, when it last read the map
		bool urgent = false;
	};
	void adopted(const Mesh &mesh);

private:
	struct Edit
	{
		v3s16 node;
		u64 press = 0, predicted = 0, answered = 0; // trace::now; 0 not yet
		bool seen = false, confirmed = false;
	};
	u64 m_press = 0;          // the last press not yet an edit's
	std::vector<Edit> m_edits; // the last few seconds'
};
