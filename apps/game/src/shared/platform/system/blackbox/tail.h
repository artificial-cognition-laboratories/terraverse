// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/shared/platform/system/log_internal.h"
#include <deque>
#include <mutex>
#include <string>
#include <vector>

namespace blackbox {

// The last lines logged at action level or above, kept for the box; a log output of its own.
class Tail : public ILogOutput {
public:
	struct Opts {
		size_t lines; // how many are kept
		size_t width; // each cut to this many bytes
	};
	explicit Tail(Opts o);

	// The kept lines, oldest first.
	std::vector<std::string> lines() const;

	void logRaw(LogLevel, std::string_view line) override;
	void log(LogLevel lev, const std::string &combined, const std::string &,
		const std::string &, std::string_view) override;

private:
	const Opts m_opts;
	mutable std::mutex m_lock;
	std::deque<std::string> m_lines;
};

} // namespace blackbox
