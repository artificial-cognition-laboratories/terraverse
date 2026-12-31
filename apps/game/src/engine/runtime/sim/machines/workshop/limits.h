// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/navigate/navigate.h"

namespace workshop {

// What a body on foot can do, as way-finding has it (library/universe/entities/navigate), from the numbers it moves by
// (movement's) where the pull is `gravity`, nodes/s². Tuned there, its ways follow.
navigate::Able limits(float gravity);

} // namespace workshop
