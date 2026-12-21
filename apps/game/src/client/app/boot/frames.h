// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "src/client/app/boot/watch.h"
#include <map>
#include <optional>
#include <string>
#include <vector>

/*
	A fixed far-view frame scenario (the config's `perf_frames`, as `bun perf:frames` runs it):
	once the world is there (boot::Watch: near and far settled), the player stands still looking
	at the horizon for `still` seconds, then flies a straight line at `speed` nodes a second for
	`move` seconds. Every frame of each phase is kept (its time, the main thread's zones, every
	counter, GPU times among them) and written as JSON when it ends. The same world and route
	give frame times that compare run to run.
*/
namespace boot {

class Frames
{
public:
	struct Opts
	{
		std::string out;      // the JSON's file
		float still = 20;     // s held still after the world settles
		float move = 25;      // s flown
		float speed = 30;     // nodes a second
		float over = 24;      // nodes over where it stood
		float limit = 300;    // s since the process started: the settling is given up on then
	};
	explicit Frames(Opts o);

	struct Pose
	{
		v3f position; // nodes ×BS
		float yaw, pitch;
	};
	// Once a frame, in the world: where the camera goes, none while it settles or once done
	std::optional<Pose> step(const v3f &standing, float dtime);
	bool done() const { return m_done; }

private:
	// One phase's frames, a column each
	struct Phase
	{
		std::vector<double> frame_ms;
		std::map<std::string, std::vector<double>> zones;    // the main thread's, ms a frame
		std::map<std::string, std::vector<double>> counters; // folded per frame
	};
	void record(Phase &phase);
	void write() const;

	Opts o;
	Watch m_watch;
	bool m_settled = false;
	double m_time = 0;           // s since it began (settled)
	u64 m_frame = 0;             // the last trace frame read
	std::optional<v3f> m_origin; // nodes
	Phase m_still, m_moving;
	bool m_done = false;
};

} // namespace boot
