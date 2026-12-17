// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/common/maths.h"

// Colours as 0xRRGGBB, mixed in fixed point (not for flora's callers).
namespace flora::colour {

uint32_t rgb(fix r, fix g, fix b);
uint32_t blend(uint32_t from, uint32_t to, fix t);

} // namespace flora::colour
