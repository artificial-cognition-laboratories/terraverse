// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <string>
#include <vector>

namespace err {

// A backtrace, as return addresses: cheap to take, named only when it's shown. Where the platform
// has no backtrace() (Windows), it's always empty and says so.
class Frames
{
public:
	static constexpr bool SUPPORTED =
#if defined(__has_include) && __has_include(<execinfo.h>)
		true;
#else
		false;
#endif

	// this thread's stack, from the caller's caller (capture's own frame and the constructor's dropped)
	static Frames capture();

	bool empty() const { return m_at.empty(); }
	// each frame as backtrace_symbols names it (addr2line -e <binary> -f -C <offset> names it further)
	std::vector<std::string> names() const;

private:
	std::vector<void *> m_at;
};

} // namespace err
