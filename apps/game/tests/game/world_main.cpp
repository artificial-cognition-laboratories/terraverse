// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The world's own tests (terraverse-world): doctest's runner over a binary that links the engine alone, no server,
// client or mods (src/CMakeLists.txt's `engine`). What it sets up first is what the engine needs of a process: a log
// to stderr, where the game's data is, and the settings at their defaults (no machine's config: a test can't depend
// on whoever runs it).
#define DOCTEST_CONFIG_IMPLEMENT
#include "library/vendors/doctest/doctest.h"

#include "src/engine/platform/settings/defaultsettings.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/system/log_internal.h"
#include "src/engine/platform/system/porting.h"

int main(int argc, char *argv[])
{
	g_logger.registerThread("Main");
	g_logger.addOutputMaxLevel(&stderr_output, LL_WARNING);
	porting::osSpecificInit();
	porting::signal_handler_init();
	porting::initializePaths();
	set_default_settings();
	Settings::createLayer(SL_GLOBAL);
	doctest::Context context(argc, argv);
	return context.run();
}
