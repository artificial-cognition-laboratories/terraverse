// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include <array>
#include <string>
#include <unordered_map>

namespace frame {

class Budget;

// One job's share of a frame, while it works: it asks more() before each unit (a mesh, a tile, a few plants)
// and stops when it says no: when what one usually costs no longer fits (a check only that time was left let
// one large far tile run 5 ms past). The first always goes, so nothing waits forever. What it took is
// counted against the frame when it's done.
class Slice
{
public:
	Slice(Budget &budget, const std::string &who, u64 allowed_us);
	~Slice();
	Slice(const Slice &) = delete;
	Slice &operator=(const Slice &) = delete;

	bool more();
	// Whether it stopped with work left (said so in the debugger, as the job's "waiting")
	void left(u32 waiting);

private:
	Budget &m_budget;
	const std::string &m_who;
	const u64 m_start, m_allowed;
	u32 m_units = 0;
	u64 m_last = 0; // when the last unit started
};

/*
	The time a frame has for work that can wait (sprint 133): adopting meshes,
	installing far tiles, choosing plants. One pool a frame, shared, so a burst
	in one system doesn't land on the frame another's already filled. Sprint
	138: the pool is the frame's slack, the frame aimed for less what the rest
	of its work takes (learnt from the frames before), so standing still a load
	comes in fast and a heavy frame takes only the least; and a job always takes
	its first unit, so nothing ever stops. Sprint 158: what the rest takes is the
	second heaviest of the last RECENT frames. Learnt as up at once and down
	gently, one hitch (a shader built, the window's events) held the pool at its
	floor for half a second, and through a world's start, hitch after hitch, the
	far view came in at 25 tiles a second with the main thread idle 60% of each
	frame. One hitch is forgotten; frames heavy again and again are counted at once.
	Outside a frame (a headless client, never begun) every slice is whole.
*/
class Budget
{
public:
	struct Opts
	{
		u64 frame_us;  // the frame aimed for
		u64 margin_us; // kept spare of it (what the frame's own work varies by)
		u64 least_us;  // the pool never below this (work must still come in)
		u64 most_us;   // nor above
	};
	explicit Budget(Opts o);

	// At each frame's start, after its wait (vsync, the cap)
	void begin();
	// At its end, before the wait: how long it worked, which the next frame's pool follows
	void end();
	// A share of what's left this frame, at most `most_us`. `who` names it in the debugger (kept by the caller,
	// a constant)
	Slice slice(const std::string &who, u64 most_us);
	// ... at least `least_us` whatever's left: for a job that must keep up whatever the frame (meshes sent to the card:
	// frames past 16.7 ms kept the pool at its floor, and finished terrain waited hundreds deep, sprint 134)
	Slice slice(const std::string &who, u64 most_us, u64 least_us);
	// For work budgeted its own way too (the far view's tiles, shared with the Planetarium): whether one costing
	// `usual_us` fits what's left, and the time one took counted
	bool room(u64 usual_us) const;
	// No frame to keep to (one being filmed: it waits for what it shows): every slice whole, or not again
	void lift(bool lifted) { m_lifted = lifted; }
	void charge(const std::string &who, u64 us);

private:
	friend class Slice;
	void spent(const std::string &who, u64 us, u32 units);
	// what one unit of a job costs lately (us)
	double &usual(const std::string &who) { return m_usual[&who]; }
	u64 left() const;
	Opts o;
	bool m_begun = false;
	bool m_lifted = false;
	u64 m_frame_start = 0;
	u64 m_worked_us = 0;
	static constexpr size_t RECENT = 16;
	std::array<u64, RECENT> m_rests{}; // the frame's own work, outside the pool's, in the last frames (a ring)
	size_t m_rest_at = 0;
	u64 m_pool_us;
	u64 m_spent_us = 0;
	std::unordered_map<const std::string *, double> m_usual; // by the job's name (a constant: its address will do)
};

} // namespace frame
