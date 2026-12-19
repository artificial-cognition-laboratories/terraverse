// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/views/view_files.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/system/porting.h"

namespace views {

std::string dir()
{
	return porting::path_cache + DIR_DELIM "views";
}

ViewFiles::ViewFiles(Opts o) :
	m_opts(std::move(o))
{}

bool ViewFiles::keep(const std::string &name, const std::string &data) const
{
	const auto ends = [&](const std::string &end) {
		return name.size() > end.size() && name.compare(name.size() - end.size(), end.size(), end) == 0;
	};
	// a mod's view, and its music (the page plays it: player.ui.music)
	if (!ends("--view.js") && !ends("--view.css") && name.find("--music--") == std::string::npos)
		return false;
	if (!fs::CreateAllDirs(m_opts.dir) || !fs::safeWriteToFile(m_opts.dir + DIR_DELIM + name, data))
		throw BaseException("views: " + name + " can't be written into " + m_opts.dir);
	actionstream << "views: " << name << " kept for the page (" << data.size() << " bytes)" << std::endl;
	return true;
}

} // namespace views
