// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <vector>

namespace fauna {

// Where one bone is this frame, in the world: its two ends, and which way its width lies
// (across it, roughly the body's right). Its height lies along dir × side.
struct Placed
{
	v3f from, to, side;
};

// A rig's bones placed, one each, in the rig's order.
using Pose = std::vector<Placed>;

} // namespace fauna
