// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/arms/told.h"

#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/util/data/serialize.h"
#include "src/engine/runtime/state/objects/activeobject.h"
#include <sstream>

namespace arms::told {

std::string message(const Told &told)
{
	std::ostringstream os(std::ios::binary);
	writeU8(os, AO_CMD_GUN);
	writeU8(os, (u8)told.doing);
	writeF32(os, told.seconds);
	writeU8(os, told.loaded);
	return os.str();
}

Told read(std::istream &is)
{
	const u8 doing = readU8(is);
	if (doing >= (u8)Doing::Count)
		throw SerializationError("a gun doing " + std::to_string(doing));
	const float seconds = readF32(is);
	return { .doing = (Doing)doing, .seconds = seconds, .loaded = readU8(is) != 0 };
}

} // namespace arms::told
