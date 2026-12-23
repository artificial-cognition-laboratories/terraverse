// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <string>

namespace engine { struct World; }
namespace look { class Catalogue; }

/*
	The soils (sprint 194: by the rock they weathered from, were four classes). A block for each rock and how stony
	it is (terragen's soilRock and soilStony), named core:soil_<rock>[_<stony>]; its param2 one of terragen's points
	of fine earth (sand, silt and clay at three levels of organic matter), each a mixture of that rock's own
	weathered minerals (terragen's soilMinerals), its clay, humus and its stones, the rock itself.

	Drawn from the same: the fine earth painted once a rock (loose, from its lightest point), a palette colouring
	each point by its own mixture against that one, and its stones laid over as pebbles of the rock. All three are
	painted at staging (bake(), by terraverse --bake-materials) and only named here.
*/
namespace soils {

// Throws BaseException naming what's wrong in world/soils.json, err (look::errors) if the matter can't be read
void registerBlocks(engine::World &world);

// Every soil's textures into dir: tf_soil_<rock>.png, its palette, and its pebbles a stoniness. Throws err
// (look::errors::CantWrite) if a file can't be written.
void bake(const look::Catalogue &catalogue, const std::string &dir);

} // namespace soils
