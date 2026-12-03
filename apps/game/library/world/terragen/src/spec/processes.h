// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/world/terragen/src/spec/code.h"
#include "library/space/system/body.h"

namespace terragen {

// A body's processes from its card, and whether life arises where it can.
Processes processesOf(const BodyCard &card, bool life);

} // namespace terragen
