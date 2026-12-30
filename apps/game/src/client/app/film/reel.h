// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/film/exposure.h"
#include <cstdio>
#include <memory>
#include <string>

namespace film {

// Where a shot's frames go, one after another: a file, or a pipe an encoder reads (terra film).
class Reel
{
public:
	explicit Reel(const std::string &path); // throws BaseException if it can't be opened
	void write(const Picture &picture);     // throws BaseException if whoever read it has gone

private:
	struct Close { void operator()(std::FILE *f) const { std::fclose(f); } };
	std::string m_path;
	std::unique_ptr<std::FILE, Close> m_file;
};

} // namespace film
