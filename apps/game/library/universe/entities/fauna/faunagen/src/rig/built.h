// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/fauna/faunagen/src/rig/rig.h"

// What each plan's rig builder shares: a rig growing a bone at a time.
namespace fauna::built {

struct Built
{
	Rig rig;
	int add(Part part, int parent, float length, Girth from, Girth to, Region region)
	{
		rig.bones.push_back(Bone{ part, parent, length, from, to, region });
		return int(rig.bones.size()) - 1;
	}
};

inline float lerp(float a, float b, float t)
{
	return a + (b - a) * t;
}

} // namespace fauna::built
