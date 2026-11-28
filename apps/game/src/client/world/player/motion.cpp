// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/motion.h"
#include "src/shared/platform/system/filesys.h"
#include "src/shared/platform/system/porting.h"
#include "src/shared/platform/settings/settings.h"
#include "src/shared/base/config.h"

std::unique_ptr<figure::Library> loadMotion()
{
	const std::string path = porting::path_share + DIR_DELIM "games" DIR_DELIM + g_settings->get("game_id") + DIR_DELIM "motion.json";
	figure::Catalogue catalogue = figure::Catalogue::load(path);
#if RUN_IN_PLACE && !TERRAVERSE_RELEASE
	const std::string candidates = porting::path_share + DIR_DELIM "motion" DIR_DELIM "candidates.json";
	if (fs::PathExists(candidates))
		catalogue = catalogue.with(figure::Catalogue::load(candidates, figure::Catalogue::Whole::PARTIAL));
#endif
	return std::make_unique<figure::Library>(std::move(catalogue));
}

std::string motionPicksPath()
{
#if RUN_IN_PLACE && !TERRAVERSE_RELEASE
	// (run in place, the share is the checkout's .output)
	const std::string path = fs::RemoveRelativePathComponents(
			porting::path_share + DIR_DELIM ".." DIR_DELIM "apps" DIR_DELIM "game" DIR_DELIM "scripts" DIR_DELIM "bake" DIR_DELIM "motion" DIR_DELIM "picks.json");
	return fs::PathExists(path) ? path : "";
#else
	return "";
#endif
}
