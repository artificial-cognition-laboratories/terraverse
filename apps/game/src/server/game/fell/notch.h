// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <functional>
#include <utility>
#include <vector>

/*
	A notch chopped in a trunk (sprint 152): what one swing takes out of the face
	it hits. Its bites line up: each is in a band of the notch's height on a grid
	of it, so swings aimed near one height make one notch. Pure: the server takes
	what this says, and the tree's judged on what's left (judge.h).
*/
namespace fell::notch {

// One swing's bite, in sixteenths: the notch's height (and its bands' grid), across the face, in from what's left.
struct Bite
{
	s32 high, wide, deep;
};

// The band of world sixteenths, low and high (inclusive), a bite aimed at height `y` is in.
std::pair<s32, s32> band(s32 y, s32 high);

// The world sixteenths one swing takes, aimed at `aim` (a world sixteenth on the face hit) on a level face whose
// outward normal is `face`: in each row of its band across the face, going in, the first `deep` that are `ours`
// (filled, and the tree's), looked for as far as `reach` in from the aim. Throws std::invalid_argument on a face
// that isn't level, or a bite that's nothing.
std::vector<v3s32> bite(v3s32 aim, v3s16 face, const Bite &b, s32 reach, const std::function<bool(v3s32)> &ours);

} // namespace fell::notch
