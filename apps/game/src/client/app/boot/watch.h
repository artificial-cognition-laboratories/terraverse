// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace boot {

/*
	How long a world took to be there, as `bun perf:boot` measures it (the config's
	`perf_boot` names the report's file). The start-up's steps are trace marks (lane
	"startup") and the join's moments trace::net events, both kept as they happen; this
	watches what comes after, frame by frame from the trace's counters: map blocks
	arriving and meshed round the player, and the far view's tiles filling to the
	horizon. Each is settled once it has had nothing left to do for HOLD; when both are
	(or LIMIT has passed) it writes the report, JSON, and is done.
*/
class Watch
{
public:
	struct Opts
	{
		std::string out;    // the report's file; none: only watched (boot::Frames, a leg's land at a new place)
		float limit = 300;  // s since the process started: written then, settled or not
		u64 since = 0;      // the trace frame it starts after: what came before isn't watched
		bool near_only = false; // settled once the near world is, whatever the far view's doing
	};
	explicit Watch(Opts o);

	// Once a frame, in the world. True once the report's written (or, with no file, once it's over): the game can end.
	bool step();
	// Whether it ended settled, not at its limit (once step() has said it's over)
	bool settled() const { return m_settled; }
	// What was still busy, for a warning: each side's work left as it last read it
	std::string busy() const;

private:
	// What a frame's counters said, kept from the last frame that reported each.
	struct Now
	{
		u64 blocks = 0;          // map blocks received so far (whole, or the client's to make)
		double decode = 0;       // waiting to be decoded
		double mesh = 0;         // mesh asks waiting
		double upload = 0;       // meshes waiting for the GPU
		double drawn = 0;        // map blocks drawn
		double far_chosen = 0;   // the far view's tiles for the eye
		double far_pending = 0;  // chosen, not built yet
		double far_holes = 0;    // land with nothing to draw
		double far_unready = 0;  // stand-ins not ready
		double far_standins = 0; // stand-ins in sight: coarser tiles drawn for finer ones
		double far_sight = 0;    // tiles in sight
	};
	// When a side last had work, and when it's held still long enough
	struct Side
	{
		std::optional<double> first; // ms: first drawn
		double busy = 0;             // ms: the last frame it had work
		bool settled = false;
	};
	void read(double at_ms, const Now &now);
	void write(bool settled) const;

	Opts o;
	u64 m_frame = 0; // the last trace frame read
	Now m_now;
	Side m_near, m_far;
	Now m_was; // the frame before
	double m_sampled = -1e9; // ms: the series' last sample
	// [ms, blocks, decode, mesh, upload, drawn, far chosen, far pending, far holes, far unready, far stand-ins, frames]
	std::vector<std::vector<double>> m_series;
	// Where the time went in each sample: ms in each zone, by "thread: zone" (a thread's
	// number dropped, so a pool's workers add up), nested zones in their parents' too
	std::map<std::string, double> m_spent;
	// The counters that say what paces the land, each a frame on average over the sample: the frame's budget for
	// what can wait (client/world/frame/budget.h: its pool, what it spent, each job's share), the server's sending
	// ("Send: ", clientiface.cpp: shells reached, blocks in flight), the mesh asks and the blocks decoding
	std::map<std::string, double> m_counters;
	u32 m_frames = 0; // frames since the last sample
	struct Load
	{
		double at;
		std::map<std::string, double> spent;
		std::map<std::string, double> counters; // a frame, on average
	};
	std::vector<Load> m_load;
	bool m_done = false;
	bool m_settled = false;

	static constexpr double HOLD_MS = 3000; // nothing to do for this long: settled
	static constexpr double SAMPLE_MS = 250;
};

} // namespace boot
