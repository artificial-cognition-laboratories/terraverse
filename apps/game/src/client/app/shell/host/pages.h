// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <string>

namespace shell {

// A page beside the one at `given` (the debugger's beside the game's or a
// lab's): that one is index.html, lab.html#terragen, or the dev server's root.
inline std::string besides(const std::string &given, const std::string &page)
{
	const std::string url = given.substr(0, given.find_first_of("#?"));
	const std::string html = ".html";
	if (url.size() > html.size() && url.compare(url.size() - html.size(), html.size(), html) == 0)
		return url.substr(0, url.rfind('/') + 1) + page;
	return url + (url.back() == '/' ? "" : "/") + page;
}

} // namespace shell
