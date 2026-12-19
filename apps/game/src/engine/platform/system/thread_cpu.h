// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <optional>

// What the calling thread has had of a core so far: its CPU time, and how often the OS took the core from it while it
// still wanted it (preempted: another thread's turn). Per frame, the difference says whether a slow frame was work or
// waiting for a core. None where the OS doesn't say (only Linux does, per thread).
struct ThreadCpu
{
	double cpu_ms = 0;
	long preempted = 0;
};
std::optional<ThreadCpu> threadCpu();
