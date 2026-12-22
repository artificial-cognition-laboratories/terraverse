// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

namespace engine { struct World; }

/*
	A block of every material the matter's tables name (sprint 192): each blend (a rock, a soil, a clay, wood,
	brick, glass, an alloy) and each ore or gem in its rock, as core:<id>, unless the world's own blocks already
	have one by that name (core:granite keeps its blending family). Each is drawn with its texture painted from
	its matter (terraverse --bake-materials at staging, laid on the world's grid), behaves as its kind does (rock is
	cracky, soil loose, clear glass lets light through), and is listed in the catalogue's Materials tab.
	Throws err (look::errors) if the tables can't be read.
*/
namespace materials {

void registerBlocks(engine::World &world);

} // namespace materials
