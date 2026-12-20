// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <functional>
#include <string>

namespace shaders {

/*
	A shader's source with each `#include "name.glsl"` line replaced by that file, read from the
	shared folder (registry/shaders/include) by `read`, which throws for one that isn't there.
	Includes may include; one including itself, round any loop, is refused. Each file's lines
	keep their own numbers in the compiler's messages (`#line`), as the shader's do (sprint 159).
*/
std::string resolveIncludes(const std::string &source, const std::string &shader,
		const std::function<std::string(const std::string &name)> &read);

} // namespace shaders
