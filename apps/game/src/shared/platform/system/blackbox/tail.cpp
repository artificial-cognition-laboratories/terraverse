// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/shared/platform/system/blackbox/tail.h"

namespace blackbox {

Tail::Tail(Opts o) :
	m_opts(o)
{
}

std::vector<std::string> Tail::lines() const
{
	std::lock_guard<std::mutex> lock(m_lock);
	return { m_lines.begin(), m_lines.end() };
}

void Tail::logRaw(LogLevel, std::string_view line)
{
	std::lock_guard<std::mutex> lock(m_lock);
	m_lines.emplace_back(line.substr(0, m_opts.width));
	if (m_lines.size() > m_opts.lines)
		m_lines.pop_front();
}

void Tail::log(LogLevel lev, const std::string &combined, const std::string &,
	const std::string &, std::string_view)
{
	logRaw(lev, combined);
}

} // namespace blackbox
