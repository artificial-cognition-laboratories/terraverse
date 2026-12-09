// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/geometry/shape/shape.h"
#include "library/base/irr_v3d.h"
#include <optional>
#include <vector>

/*
	A felled tree laid as a log (sprint 152): its stem as it stood over the cut,
	round, lying along a level axis, tapering as the stem did. A trunk wider than
	a block is laid as runs side by side, each a log the axe cuts (peel.h). Pure.
*/
namespace fell::log {

// Sixteenths: a stem thinner than this isn't log (its wood comes as offcuts).
constexpr double THINNEST = 2;

// A block of the log: where, along it (0 its butt), its shape (none: whole) and the sixteenths it fills.
struct Block
{
	v3s16 at;
	int along;
	std::optional<shape::Shape> shape;
	size_t cells;
};

// A log along `axis` (0 x, 2 z) from the node `start` (its butt's) toward `sign` (±1), a node for each of `radii`
// (the stem's radius at each node's middle, sixteenths), round the middle of `start`'s row. Throws
// std::invalid_argument on an axis that isn't level, or a sign that isn't one.
std::vector<Block> lay(v3s16 start, int axis, int sign, const std::vector<double> &radii);

} // namespace fell::log
