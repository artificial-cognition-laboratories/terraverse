// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/shared/platform/system/realtime.h"

#ifdef __linux__

#include <cstdlib>
#include <sys/resource.h>

namespace realtime {

void keepUnlimited()
{
	setenv("DISABLE_RTKIT", "1", 0);
}

std::optional<uint64_t> limit()
{
	rlimit now = {};
	if (getrlimit(RLIMIT_RTTIME, &now) != 0 || now.rlim_max == RLIM_INFINITY)
		return std::nullopt;
	return (uint64_t)now.rlim_max;
}

} // namespace realtime

#else

namespace realtime {

void keepUnlimited() {}
std::optional<uint64_t> limit() { return std::nullopt; }

} // namespace realtime

#endif
