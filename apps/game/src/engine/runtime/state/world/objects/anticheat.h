// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// What the server checks its players' bodies for (the setting anticheat_flags): read where a body is moved
// (player_sao), set by the settings' defaults.
#pragma once

#include "src/engine/platform/util/text/string.h"

enum {
	AC_DIGGING     = 0x01,
	AC_INTERACTION = 0x02,
	AC_MOVEMENT    = 0x04
};

constexpr const static FlagDesc flagdesc_anticheat[] = {
	{"digging",     AC_DIGGING},
	{"interaction", AC_INTERACTION},
	{"movement",    AC_MOVEMENT},
	{NULL,          0}
};
