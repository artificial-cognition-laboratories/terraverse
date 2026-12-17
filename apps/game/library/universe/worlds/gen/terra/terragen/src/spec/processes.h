// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/terra/terragen/src/spec/code.h"
#include "library/universe/space/system/system.h"

namespace terragen {

// A body's processes from its card, and whether life arises where it can.
Processes processesOf(const BodyCard &card, bool life);

} // namespace terragen
