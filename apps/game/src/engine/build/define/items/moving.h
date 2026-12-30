// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/arms/src/works.h"
#include "library/universe/form/voxels/voxels.h"
#include <iosfwd>
#include <optional>
#include <vector>

/*
	A gun as it's drawn working (sprint 208): its parts, each its own voxels and how far it goes, and what its drawing
	needs of how it works. When each part moves is arms::works; what's sent here is where to. All in cells of the whole
	gun's grid (its item's voxels, which its handles are given in too).
*/
namespace moving {

struct Piece
{
	arms::works::Part part = arms::works::Part::BODY;
	v3f at;             // its grid's corner
	v3f by;             // how far it goes, all the way through its travel
	v3f about, turn;    // the point it turns about, and how far (degrees about x, y and z): all the way, or a shot's worth
	voxels::Voxels voxels;
};

struct Works
{
	arms::Action action = arms::Action::SEMI;
	arms::Loads loads = arms::Loads::WHOLE;
	float interval = 1; // s between shots
	float recoil = 0;   // m/s
	float draw = 0;     // s to draw it
	float zoom = 1.33f;
	std::vector<Piece> pieces; // the first its body; empty: the gun's all one, its item's voxels
};

void serialize(std::ostream &os, const std::optional<Works> &works);
std::optional<Works> deSerialize(std::istream &is); // throws SerializationError, voxels::Error

} // namespace moving
