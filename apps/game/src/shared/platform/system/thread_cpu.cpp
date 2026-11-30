// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/shared/platform/system/thread_cpu.h"

#if defined(__linux__)
#include <sys/resource.h>
#endif

std::optional<ThreadCpu> threadCpu()
{
#if defined(__linux__)
	rusage u{};
	if (getrusage(RUSAGE_THREAD, &u) != 0)
		return std::nullopt;
	ThreadCpu out;
	out.cpu_ms = (u.ru_utime.tv_sec + u.ru_stime.tv_sec) * 1000.0 + (u.ru_utime.tv_usec + u.ru_stime.tv_usec) / 1000.0;
	out.preempted = u.ru_nivcsw;
	return out;
#else
	return std::nullopt;
#endif
}
