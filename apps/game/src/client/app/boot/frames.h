// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "src/client/app/boot/watch.h"
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

/*
	A fixed frame scenario (the config's `perf_frames`): once the world is there (boot::Watch: near
	and far settled), the camera runs a list of legs, each a place, a look and a speed, held for a
	while. Every frame of a leg is kept (its time, the main thread's zones, every counter, GPU times
	among them) and written as JSON, a phase a leg, when the last ends. The same world and legs give
	frame times that compare run to run.

	`bun perf:frames` runs two legs from where the player stands: still at the horizon, then flown in
	a straight line. `bun perf:march` runs fixed views, each given its warm-up (the land round a new
	place arriving, not recorded) and ending with a few frames of the ground march's census
	(`ground_march_census`: its pixels and steps counted, march::Census), which are its own phase.
*/
namespace boot {

class Frames
{
public:
	struct Leg
	{
		std::string name;    // its phase in the report
		v3f at;              // nodes: where the camera starts (from where the player stood, when `relative`)
		bool relative = true;
		float yaw = 0, pitch = 0; // degrees
		v3f velocity;        // nodes a second
		float warm = 0;      // s at most at its start, not recorded, while the land round it arrives (its own watch: once
		                     // blocks and far tiles have been still a while it's recorded, sooner than this)
		float hold = 10;     // s recorded
		u32 census = 0;      // frames of the march's census after it ("<name>.census"); 0: none
		bool near_only = false; // its warm-up waits for the near world alone (the march's census never sees the far)
	};
	struct Opts
	{
		std::string out;      // the JSON's file
		std::vector<Leg> legs;
		float limit = 300;    // s since the process started: the settling is given up on then
		bool near_only = false; // the first leg waits for the near world alone, not the far view's last tile
	};
	explicit Frames(Opts o);
	// From the legs' file (JSON: a list of legs, their fields as Leg's), checked here
	struct Files
	{
		std::string out;  // the report's
		std::string legs; // the legs'
		float limit = 300;
		bool near_only = false;
	};
	static std::unique_ptr<Frames> boot(const Files &files);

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
		bool settled = true; // its land had settled when it began (or its warm-up ran out)
	};
	Phase &phase(const std::string &name);
	void record(Phase *phase); // the frames ended since the last call: into `phase`, or skipped
	void write() const;

	Opts o;
	Watch m_watch;
	bool m_settled = false;
	std::optional<v3f> m_origin; // nodes: where the player stood once it settled
	size_t m_leg = 0;
	double m_time = 0;           // s into the leg's recording (after its warm-up)
	std::unique_ptr<Watch> m_land; // the leg's warm-up: its land arriving; none once it's done
	bool m_warming = false;        // the leg's warm-up began (it's had its watch)
	u32 m_census = 0;            // census frames shown so far in the leg
	u64 m_frame = 0;             // the last trace frame read
	std::vector<std::pair<std::string, Phase>> m_phases; // in the order recorded
	// where the frames drawn since the last step go (none while a leg warms): used at the next step's start,
	// before a phase can be added (which moves them), then found again
	Phase *m_into = nullptr;
	bool m_done = false;
};

} // namespace boot
