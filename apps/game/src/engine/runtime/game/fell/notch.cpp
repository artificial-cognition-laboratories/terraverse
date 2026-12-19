// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/fell/notch.h"

#include <cstdlib>
#include <stdexcept>

namespace fell::notch {

namespace {
constexpr s32 OUTSIDE = 8; // sixteenths out from the aim a row's looked along from
// floored, as the world's grid is
s32 down(s32 v, s32 by) { return v >= 0 ? v / by : -((-v + by - 1) / by); }
} // namespace

std::pair<s32, s32> band(s32 y, s32 high)
{
	const s32 low = down(y, high) * high;
	return { low, low + high - 1 };
}

std::vector<v3s32> bite(v3s32 aim, v3s16 face, const Bite &b, s32 reach, const std::function<bool(v3s32)> &ours)
{
	if (face.Y != 0 || std::abs(face.X) + std::abs(face.Z) != 1)
		throw std::invalid_argument("fell::notch: a trunk's chopped from a side");
	if (b.high < 1 || b.wide < 1 || b.deep < 1)
		throw std::invalid_argument("fell::notch: a bite of nothing");
	// in: against the face's normal; across: the other level axis
	const v3s32 in(-face.X, 0, -face.Z), across(face.Z != 0 ? 1 : 0, 0, face.X != 0 ? 1 : 0);
	const s32 at_across = face.X != 0 ? aim.Z : aim.X;
	const auto [low, high] = band(aim.Y, b.high);
	std::vector<v3s32> out;
	for (s32 y = low; y <= high; y++)
		for (s32 u = at_across - b.wide / 2; u < at_across - b.wide / 2 + b.wide; u++) {
			// from a little outside where it was aimed (the rows beside an old notch stand further out), in
			v3s32 c = aim - in * OUTSIDE + across * (u - at_across);
			c.Y = y;
			int taken = 0;
			for (s32 step = -OUTSIDE; step <= reach && taken < b.deep; step++, c += in)
				if (ours(c)) {
					out.push_back(c);
					taken++;
				}
		}
	return out;
}

} // namespace fell::notch
