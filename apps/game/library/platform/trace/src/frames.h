// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include "library/platform/trace/src/net.h"
#include <string>
#include <utility>
#include <vector>

/*
	Frames: the main thread marks where each frame ends, and each frame keeps
	what every thread spent in each zone, the counters folded, and the
	messages moved. Twenty seconds of them are kept for the debugger.
*/
namespace trace {

struct Frame
{
	u64 id;
	u64 start, end;
	// Each thread's time in each zone it closed during the frame, by name,
	// nested ones included (a zone's time is in its parent's too).
	struct Thread
	{
		std::string thread;
		std::vector<std::pair<u32, u64>> parts;
	};
	std::vector<Thread> threads;
	// Each counter reported during the frame, folded (Fold).
	std::vector<std::pair<u32, double>> counters;
	// The messages the client sent and received during the frame, by type.
	std::vector<net::Total> net;
};

// The end of a frame (and the start of the next), on the main thread.
void frame();

// Frames ended after `id`, oldest first (as many as are kept).
std::vector<Frame> framesSince(u64 id);

} // namespace trace
