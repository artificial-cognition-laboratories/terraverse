// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/trace/trace.h"
#include <ostream>
#include <vector>

namespace shell {

/*
	The report's sections that read the frames as the debugger's Live tab
	does: each zone's time a frame by its group (the Live tab's row), each
	hitch blamed on what ran over its usual, and the far view's tile builds
	by level. Each writes one section of summary.md.
*/
namespace perf_sections {

// "## Zones a frame, by group": per zone (every thread of a kind together) its mean, p99 and volatility a frame.
void groups(std::ostream &out, const std::vector<trace::Frame> &frames);

// "## Hitches, by what ran over its usual": each over-budget frame's main-thread zones that took well over their median.
void hitches(std::ostream &out, const std::vector<trace::Frame> &frames);

// "## Far tiles": builds by level (count, p50, p95, max) from the spans kept, and the workers' counters summed.
void far(std::ostream &out, const std::vector<trace::Frame> &frames, const std::vector<trace::Track> &tracks);

} // namespace perf_sections

} // namespace shell
