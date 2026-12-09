// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/server/world/run/machines/piece/machine.h"
#include <iosfwd>
#include <string>

/*
	A machine's joints as its text has them (split from machine.cpp, sprint 143). Each version
	adds to a joint: TFM5 its spring, TFM7 its control.
*/
namespace piece::links {

// Which of "TFM1" to "TFM8" a text begins with; 0: none (an object's, or a piece's).
int versionOf(const std::string &text);
// Throws SerializationError on a joint that isn't one.
Machine::Link read(std::istream &is, int version);
// As the latest version has it.
void write(std::ostream &os, const Machine::Link &l);

} // namespace piece::links
