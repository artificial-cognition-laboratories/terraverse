// Terraverse: a cell's heights, and a height's node.
#pragma once

#include "library/universe/entities/navigate/src/cell.h"

namespace navigate {

// The node a height (sixteenths) is in.
constexpr int down(int height) { return height >= 0 ? height / STEPS : -((-height + STEPS - 1) / STEPS); }
// What a node has solid at its middle (side −1) or by a side, from its base.
inline int highest(const Cell &c, int side) { return side < 0 ? c.top : c.sides[side]; }

} // namespace navigate
