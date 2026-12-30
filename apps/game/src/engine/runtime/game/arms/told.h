// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include <iosfwd>
#include <string>

/*
	What everyone's told of a gun in a player's hands (AO_CMD_GUN, sprint 208), so its works move on every figure
	alike: it fired, it's being loaded, it's drawn. The one who holds it draws their own shots at once.
*/
namespace arms::told {

enum class Doing : u8 { FIRED, LOADING, DRAWING, STOPPED, Count };

struct Told
{
	Doing doing = Doing::STOPPED;
	float seconds = 0;  // LOADING, DRAWING: how long it takes
	bool loaded = true; // a round's left in it
};

std::string message(const Told &told); // the whole message, its command first
Told read(std::istream &is);           // what follows the command; throws SerializationError

} // namespace arms::told
