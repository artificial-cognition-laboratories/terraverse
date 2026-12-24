#pragma once

#include "library/platform/base/irr_v3d.h"
#include <functional>

/*
	Ladder (sprint 201): a body on something climbable (a ladder, a vine) goes up it while it's walked into or Space
	is held, holds where it is crouched, and lets itself down slowly otherwise, whatever walking would have done with
	its height; across, it moves as it would.
*/
namespace movement {

class Ladder
{
public:
	struct Opts
	{
		// whether what's at a place is climbable; may be empty (nothing is)
		std::function<bool(const v3d &)> climbable;
	};
	explicit Ladder(Opts opts) : m_opts(std::move(opts)) {}

	struct On
	{
		v3d foot;
		float ahead = 0;   // the controls, −1..1
		bool jump = false; // Space held
		bool hold = false; // crouched
		bool free = true;  // walking: not flying, climbing an edge or down
	};
	// What walking wanted, `next`, as it is on a ladder: its height's rate replaced. As it was, off one.
	v3f step(const On &on, v3f next);
	bool on() const { return m_on; }

	static constexpr float UP = 2.4f;    // nodes/s, climbing
	static constexpr float DOWN = 2.0f;  // nodes/s, let down

private:
	Opts m_opts;
	bool m_on = false;
};

} // namespace movement
