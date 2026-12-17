// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "library/universe/worlds/sim/flora/sprig/sprig.h"
#include <matrix4.h>
#include <SColor.h>
#include <string>

namespace plants {

// A plant standing in the map: what the map block at its foot keeps of it, where it stands and how it's lit.
struct Standing
{
	v3s16 block, foot; // its foot's block, and its foot node
	sprig::Sprig sprig;
	video::SColor light; // encoded, as an object's (day, night)
	core::matrix4 local; // its mesh (blocks from its foot's floor) to its block's mesh coordinates, stood as it stands
	float floor = 0;     // its floor, nodes over its foot node's (plants::standing): where it stands in the map, unbent
	std::string picked;  // its fruit picked (sprint 178: picked::text, from its foot's metadata): drawn without them
};

// A plant as its block keeps it, before it's placed: its foot in the block, its sprig, its fruit picked
struct Rooted
{
	v3s16 rel;
	sprig::Sprig sprig;
	std::string picked;
};

} // namespace plants
