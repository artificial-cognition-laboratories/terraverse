// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/platform/error/src/frames.h"

#include <cstdlib>
#include <new>
#if defined(__has_include) && __has_include(<execinfo.h>)
#include <execinfo.h>
#endif

namespace err {

namespace {
constexpr int MOST = 48;
constexpr int SKIP = 2; // capture() and the Error being made
} // namespace

Frames Frames::capture()
{
	Frames f;
	if constexpr (SUPPORTED) {
		void *at[MOST + SKIP];
		const int n = backtrace(at, MOST + SKIP);
		if (n > SKIP)
			f.m_at.assign(at + SKIP, at + n);
	}
	return f;
}

std::vector<std::string> Frames::names() const
{
	std::vector<std::string> out;
	if constexpr (SUPPORTED) {
		if (m_at.empty())
			return out;
		char **names = backtrace_symbols(m_at.data(), static_cast<int>(m_at.size()));
		if (!names) // (out of memory: the addresses alone)
			throw std::bad_alloc();
		for (size_t i = 0; i < m_at.size(); i++)
			out.emplace_back(names[i]);
		std::free(names);
	}
	return out;
}

} // namespace err
