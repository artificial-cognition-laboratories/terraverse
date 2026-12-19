// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/motion.h"
#include "library/universe/entities/figure/figure.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/system/porting.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/platform/base/config.h"

std::unique_ptr<figure::Library> loadMotion()
{
	// (baked when the game's staged: its JSON is the source, never read here)
	return std::make_unique<figure::Library>(figure::baked::open(motionStagedPath()));
}

std::string motionStagedPath()
{
	return porting::path_share + DIR_DELIM "games" DIR_DELIM + g_settings->get("game_id") + DIR_DELIM "motion";
}

std::string motionSourcePath()
{
#if RUN_IN_PLACE && !TERRAVERSE_RELEASE
	// (run in place, the share is the checkout's .output)
	const std::string path = fs::RemoveRelativePathComponents(
			porting::path_share + DIR_DELIM ".." DIR_DELIM "apps" DIR_DELIM "game" DIR_DELIM "assets" DIR_DELIM "motion");
	return fs::PathExists(path) ? path : "";
#else
	return "";
#endif
}
