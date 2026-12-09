// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/server/world/run/machines/piece/machine.h"
#include <iosfwd>
#include <vector>

/*
	The crowns a machine carries (sprint 152: a felled tree's) as its text has
	them, from TFM8: how many, then each one's sprig (its forest, its plant, its
	pose) and its foot's node on the first part's grid.
*/
namespace piece::crowns {

// Throws SerializationError on a crown that isn't one.
std::vector<Machine::Crown> read(std::istream &is);
void write(std::ostream &os, const std::vector<Machine::Crown> &crowns);

} // namespace piece::crowns
