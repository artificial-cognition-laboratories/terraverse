// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <string>

namespace views {

// Where the page finds mods' view bundles (shell://view/, sprint 187): the client writes them as they
// arrive, the shell serves them. One folder, overwritten by each server joined.
std::string dir();

// A mod's view bundle (`<prefix>--view.js`, `--view.css`), arrived as media: kept in dir() for the
// page's frames to load. Every other file is another's.
class ViewFiles
{
public:
	struct Opts { std::string dir = views::dir(); };
	explicit ViewFiles(Opts o);

	// Whether it's a view file: true once it's kept. A view file that can't be written throws.
	bool keep(const std::string &name, const std::string &data) const;

private:
	Opts m_opts;
};

} // namespace views
