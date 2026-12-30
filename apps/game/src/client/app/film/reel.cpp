// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/film/reel.h"
#include "src/engine/platform/base/exceptions.h"
#include <cerrno>
#include <csignal>
#include <cstring>

namespace film {

Reel::Reel(const std::string &path) : m_path(path)
{
#ifndef _WIN32
	std::signal(SIGPIPE, SIG_IGN); // (an encoder that dies is a failed write, said below, not our end)
#endif
	m_file.reset(std::fopen(path.c_str(), "wb"));
	if (!m_file)
		throw BaseException("film: " + path + " can't be written: " + std::strerror(errno));
}

void Reel::write(const Picture &picture)
{
	if (std::fwrite(picture.rgb.data(), 1, picture.rgb.size(), m_file.get()) != picture.rgb.size())
		throw BaseException("film: " + m_path + " stopped taking frames: " + std::strerror(errno));
}

} // namespace film
