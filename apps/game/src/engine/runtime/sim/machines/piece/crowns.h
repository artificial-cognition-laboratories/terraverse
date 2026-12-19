// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/sim/machines/piece/machine.h"
#include <iosfwd>
#include <vector>

/*
	The crowns a machine carries (sprint 152: a felled tree's) as its text has
	them, from TFM8: how many, then each one's sprig (its forest, its plant, its
	pose) and its foot's node on the first part's grid. And from TFM9 the rods
	it collides as (sprint 156: the tree's wood and leaves): how many, then
	each one's ends, radius and density.
*/
namespace piece::crowns {

// Throws SerializationError on a crown that isn't one.
std::vector<Machine::Crown> read(std::istream &is);
void write(std::ostream &os, const std::vector<Machine::Crown> &crowns);
std::vector<Machine::Rod> readRods(std::istream &is);
void writeRods(std::ostream &os, const std::vector<Machine::Rod> &rods);

} // namespace piece::crowns
