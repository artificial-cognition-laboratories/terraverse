// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/derive/beams.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/mesh.h"
#include <cstdint>
#include <vector>

/*
	How a plant's faces are painted past their part's one colour (sprint 173): each voxel a fleck lighter or darker
	(and bark in furrows up the stem: derive/shell.h), its leaves lighter and yellower at its tips where it's young,
	its twigs lighter than its trunk, its foot mossed toward the ground, and a fruit blushed deeper toward its end. All of it from the plant itself, on
	whoever draws it: nothing new is kept or sent. Floats: what's seen.
*/
namespace flora::mesh::paint {

// Each quad's Quad::young and Quad::thin, from the beam its bone is (a plant's bones are its beams first, in order)
void apply(std::vector<Quad> &quads, const Graph &graph, const std::vector<Beam> &beams);

// A corner's colour (0xRRGGBB) before the sky's shade: `base`, its part's colour as the caller has it, painted as
// the quad says, and mossed by how near the ground the corner is
uint32_t corner(const Quad &quad, int k, uint32_t base);

// A crown's leaves seen from afar, a voxel a block or more (sprint 178): its outside is its tips, young, so lighter and
// yellower than its part's colour; drawn as that colour, the far woods read darker than the near at noon, on their tops
uint32_t outside(uint32_t leaf);

} // namespace flora::mesh::paint
