// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

/*
	The door to trace: the always-on recorder behind the debugger's Perf, Network
	and Memory tabs (README.md). Any thread records; the debugger reads.

	zones     named spans of time on any thread, and TF_ZONE
	counters  values reported during a frame, folded per frame
	frames    the main thread's frame boundaries and what each held
	marks     named spans kept for good: a start-up's waterfall
	owned     who holds how much memory
	net       every message the client sent and received
	report    the whole session's performance, as Markdown on disk
*/
#include "library/platform/trace/src/zones.h"
#include "library/platform/trace/src/counters.h"
#include "library/platform/trace/src/frames.h"
#include "library/platform/trace/src/marks.h"
#include "library/platform/trace/src/owned.h"
#include "library/platform/trace/src/net.h"
#include "library/platform/trace/src/report.h"
