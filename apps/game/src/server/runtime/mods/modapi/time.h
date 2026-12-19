// The game's clock as mods move it: skipping the universe forward, and pausing, stepping and
// running it faster or slower (for labs and admins). The server asks pace() each step how much
// time that step is; a paused game still opens the mods' windows, so a mod can resume it.
#pragma once

#include "src/server/runtime/mods/sidecar/handlers.h"

class WorldClock;

namespace modapi {

class Time {
public:
	struct Opts {
		WorldClock &clock;
		double &now;  // the mods' game time
	};
	explicit Time(Opts o);

	sidecar::Entries calls();

	// The time a server step of `dtime` real seconds is: 0 while paused (unless a step was asked
	// for: then `steplen`), else dtime × rate.
	float pace(float dtime, float steplen);
	bool paused() const { return m_paused; }

private:
	WorldClock &m_clock;
	double &m_now;
	bool m_paused = false;
	u32 m_ticks = 0;     // steps still to run while paused
	float m_rate = 1.f;
};

} // namespace modapi
