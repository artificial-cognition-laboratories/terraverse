// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <cstdint>
#include <optional>

/*
	Linux's limit on how long a realtime thread may run without blocking
	(RLIMIT_RTTIME). Past it the kernel sends the whole process SIGKILL, and logs
	nothing. PipeWire's client library sets it for every process that opens a
	sound device; where there's no RTKit (2026-12-03) it sets it to 0, and 0 can't
	be raised again. None of our threads is realtime, but the kernel makes one so
	for a moment when it was starved inside an RCU read (RCU_BOOST: our
	SCHED_IDLE workers on a busy machine), and the game was gone.
*/
namespace realtime {

// PipeWire told to leave the limit alone (DISABLE_RTKIT, unless the player set it): before any
// thread, and before sound or Chromium. Its audio thread is then an ordinary one.
void keepUnlimited();
// The hard limit now, in microseconds; none: unlimited, or not Linux.
std::optional<uint64_t> limit();

} // namespace realtime
