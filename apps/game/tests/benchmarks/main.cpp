// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// terraverse-bench: the benchmarks that need only the engine and the libraries (tests/benchmarks/engine,
// library), doctest's runner over a binary linking the engine alone, set up as terraverse-world is: a log to
// stderr, the game's data, the settings at their defaults. `bun perf` runs it with --no-skip.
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
